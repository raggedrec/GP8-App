// The file with the player's own patches. All tests in this program use a file of their own in a temporary folder.
#include "plugin/PatchBank.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <cstdlib>

namespace {

constexpr const char* kSharedFile = "RACK_EIGHT_TEST_PATCHES";  // for tests that need a second program

void setShared(const juce::String& path) {
#if JUCE_WINDOWS
    _putenv_s(kSharedFile, path.toRawUTF8());
#else
    setenv(kSharedFile, path.toRawUTF8(), 1);
#endif
}

struct OwnPatchFile : Catch::EventListenerBase {
    using EventListenerBase::EventListenerBase;
    juce::File folder;

    void testRunStarting(const Catch::TestRunInfo&) override {
        if (const auto* shared = std::getenv(kSharedFile)) {
            PatchBank::useFile(juce::File(juce::String(shared)));
            return;
        }
        folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                     .getChildFile("RackEightTests-" + juce::Uuid().toString());
        folder.createDirectory();
        PatchBank::useFile(folder.getChildFile("patches.xml"));
    }
    void testCasePartialStarting(const Catch::TestCaseInfo&, std::uint64_t) override {
        if (folder == juce::File())
            return;
        folder.deleteRecursively();
        folder.createDirectory();
    }
    void testRunEnded(const Catch::TestRunStats&) override {
        if (folder != juce::File())
            folder.deleteRecursively();
    }
};
CATCH_REGISTER_LISTENER(OwnPatchFile)

// A patch with a value of its own in every place.
Patch example(int seed) {
    Patch patch;
    for (size_t i = 0; i < patch.values.size(); ++i) {
        const int range = static_cast<int>(kControls[i].most - kControls[i].least) + 1;
        patch.values[i] = kControls[i].least + static_cast<float>((seed * 31 + static_cast<int>(i) * 7) % range);
    }
    for (size_t i = 0; i < patch.on.size(); ++i)
        patch.on[i] = (seed >> i) % 2 != 0;
    patch.pedal = seed % 28;
    patch.name = "Sound " + std::to_string(seed);
    return patch;
}

juce::Array<juce::File> filesNamed(const juce::String& pattern) {
    return PatchBank::file().getParentDirectory().findChildFiles(juce::File::findFiles, false, pattern);
}

void storeHalf(int first) {
    PatchBank bank;
    for (int slot = first; slot < 64; slot += 2)
        CHECK(bank.write(slot, example(slot)).wasOk());
}

}  // namespace

TEST_CASE("the tests never touch the player's own patches") {
    CHECK_FALSE(PatchBank::file().isAChildOf(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)));
    CHECK(PatchBank::file().getParentDirectory().isDirectory());
}

TEST_CASE("a stored patch comes back exactly, and the others stay the factory's") {
    PatchBank bank;
    CHECK(bank.written() == 0);
    CHECK(bank.read(0) == factoryPatches()[0]);
    CHECK(bank.write(5, example(77)).wasOk());
    CHECK(bank.write(127, example(200)).wasOk());
    CHECK(bank.write(5, example(78)).wasOk());
    PatchBank other;
    for (auto* each : {&bank, &other}) {
        CHECK(each->written() == 2);
        CHECK(each->read(5) == example(78));
        CHECK(each->read(127) == example(200));
        for (int slot = 0; slot < kPatches; ++slot)
            if (slot != 5 && slot != 127) {
                INFO(slotName(slot));
                CHECK(each->read(slot) == factoryPatches()[static_cast<size_t>(slot)]);
            }
    }
    CHECK_FALSE(bank.damaged());
}

TEST_CASE("another program's patches show up without a restart") {
    PatchBank bank, other;
    CHECK(bank.written() == 0);
    CHECK(other.write(3, example(1)).wasOk());
    CHECK(bank.read(3) == example(1));
}

TEST_CASE("every name comes back exactly") {
    PatchBank bank;
    std::vector<std::string> names{"\"&<>'\x5c\x7e\x7f x", "", " a", "16 letters, all!"};
    for (int first = 32; first < 128; first += 16) {
        std::string name;
        for (int c = first; c < first + 16; ++c)
            name.push_back(static_cast<char>(c));
        names.push_back(name);
    }
    for (size_t i = 0; i < names.size(); ++i) {
        auto patch = example(static_cast<int>(i));
        patch.name = names[i];
        CHECK(bank.write(static_cast<int>(i), patch).wasOk());
    }
    PatchBank other;
    for (size_t i = 0; i < names.size(); ++i) {
        INFO(names[i]);
        CHECK(other.read(static_cast<int>(i)).name == names[i]);
    }
    auto blank = example(1);
    blank.name = std::string(16, ' ');
    CHECK(bank.write(60, blank).wasOk());
    CHECK(PatchBank().read(60).name.empty());
}

// On a Mac and on Linux the lock keeps other programs out, but not other threads. So these need a second program.
TEST_CASE("stores the even slots", "[.even]") { storeHalf(0); }
TEST_CASE("stores the odd slots", "[.odd]") { storeHalf(1); }
TEST_CASE("holds the patch file", "[.hold]") {
    juce::InterProcessLock lock(PatchBank::file().getFullPathName() + ".lock");
    REQUIRE(lock.enter(1000));
    PatchBank::file().getSiblingFile("held").create();
    juce::Thread::sleep(3000);
}

TEST_CASE("two programs storing at once lose nothing") {
    const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName();
    setShared(PatchBank::file().getFullPathName());
    juce::ChildProcess even, odd;
    REQUIRE(even.start(juce::StringArray{self, "[.even]"}));
    REQUIRE(odd.start(juce::StringArray{self, "[.odd]"}));
    for (auto* child : {&even, &odd}) {
        const auto said = child->readAllProcessOutput();
        INFO(said.toStdString());
        CHECK(said.contains("All tests passed"));
    }
    PatchBank bank;
    CHECK(bank.written() == 64);
    for (int slot = 0; slot < 64; ++slot) {
        INFO(slotName(slot));
        CHECK(bank.read(slot) == example(slot));
    }
}

TEST_CASE("a file that another program holds is busy") {
    const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName();
    setShared(PatchBank::file().getFullPathName());
    juce::ChildProcess holder;
    REQUIRE(holder.start(juce::StringArray{self, "[.hold]"}));
    for (int i = 0; i < 200 && !PatchBank::file().getSiblingFile("held").exists(); ++i)
        juce::Thread::sleep(10);
    REQUIRE(PatchBank::file().getSiblingFile("held").exists());
    PatchBank bank;
    CHECK(bank.write(1, example(1)).getErrorMessage() == "FILE IS BUSY");
    CHECK(bank.restoreFactory().getErrorMessage() == "FILE IS BUSY");
    holder.waitForProcessToFinish(5000);
    CHECK(bank.write(1, example(1)).wasOk());
}

TEST_CASE("a damaged file is kept, not overwritten") {
    PatchBank().write(9, example(9));
    const auto whole = PatchBank::file().loadFileAsString();
    for (const auto& contents : {juce::String(), whole.substring(0, whole.length() / 2),
                                 whole.upToLastOccurrenceOf("</", false, false), juce::String("Dear diary"),
                                 juce::String("<SONG/>")}) {
        INFO(contents.toStdString());
        for (const auto& old : filesNamed("patches-damaged-*.xml"))
            old.deleteFile();
        REQUIRE(PatchBank::file().replaceWithText(contents));
        PatchBank bank;
        CHECK(bank.damaged());
        CHECK(bank.written() == 0);
        CHECK(bank.read(9) == factoryPatches()[9]);
        CHECK(PatchBank::file().loadFileAsString() == contents);  // only looking changes nothing
        CHECK(bank.write(3, example(3)).wasOk());
        CHECK_FALSE(bank.damaged());
        CHECK(PatchBank().read(3) == example(3));
        const auto kept = filesNamed("patches-damaged-*.xml");
        REQUIRE(kept.size() == 1);
        CHECK(kept[0].loadFileAsString() == contents);
    }
}

TEST_CASE("a file that cannot be written says so") {
    PatchBank bank;
    SECTION("a folder is in its place") {
        PatchBank::file().createDirectory();
        CHECK(bank.write(3, example(3)).getErrorMessage() == "CAN'T WRITE FILE");
        CHECK(PatchBank::file().isDirectory());
    }
    SECTION("it is locked by the player") {
        CHECK(bank.write(3, example(2)).wasOk());
        REQUIRE(PatchBank::file().setReadOnly(true));
        CHECK(bank.write(3, example(3)).getErrorMessage() == "CAN'T WRITE FILE");
        CHECK(bank.read(3) == example(2));
        CHECK(PatchBank().read(3) == example(2));
        PatchBank::file().setReadOnly(false);
        return;
    }
    CHECK(bank.read(3) == factoryPatches()[3]);
}

TEST_CASE("a newer file is read but never written") {
    const juce::String text(R"(<PATCHES version="2"><PATCH slot="A-1-4" name="Later" pedal="1" on="1" df_sens="7"/></PATCHES>)");
    REQUIRE(PatchBank::file().replaceWithText(text));
    PatchBank bank;
    CHECK(bank.read(3).name == "Later");
    CHECK(bank.read(3).values[0] == 7.0f);
    CHECK(bank.write(3, example(3)).getErrorMessage() == "NEEDS NEWER APP");
    CHECK(PatchBank::file().loadFileAsString() == text);
}

TEST_CASE("values out of range are pulled in") {
    REQUIRE(PatchBank::file().replaceWithText(
        R"(<PATCHES version="1">
             <PATCH slot="A-1-1" name="One name that is far too long" pedal="99" on="0 2 9 -4 x" cs_attack="500" eq_hi="-80" dd_time="5000" df_up="7"/>
             <PATCH slot="A-1-2" pedal="-3" cs_attack="-3" cs_sustain="nan" dd_time="1e99" ds_dist="12.4"/>
             <PATCH slot="C-9-9" name="Nowhere"/>
             <PATCH name="Nowhere"/>
           </PATCHES>)"));
    PatchBank bank;
    CHECK_FALSE(bank.damaged());
    CHECK(bank.written() == 2);
    const auto one = bank.read(0), two = bank.read(1);
    CHECK(one.name == "One name that is");
    CHECK(one.pedal == 0);
    CHECK(one.on == std::array<bool, 8>{false, true, false, false, false, false, false, false});
    CHECK(one.values[4] == 100.0f);
    CHECK(one.values[14] == -50.0f);
    CHECK(one.values[19] == 1000.0f);
    CHECK(one.values[3] == 1.0f);
    CHECK(one.values[5] == 50.0f);  // not in the file
    CHECK(two.name.empty());
    CHECK(two.pedal == 0);
    CHECK(two.values[4] == 0.0f);
    CHECK(two.values[5] == 50.0f);
    CHECK(two.values[19] == 1000.0f);
    CHECK(two.values[10] == 12.0f);
}

TEST_CASE("restoring keeps a copy") {
    PatchBank bank;
    CHECK(bank.restoreFactory().wasOk());  // nothing to do
    for (int slot : {1, 2, 3})
        CHECK(bank.write(slot, example(slot)).wasOk());
    CHECK(bank.written() == 3);
    CHECK(bank.restoreFactory().wasOk());
    CHECK(bank.written() == 0);
    CHECK(bank.read(2) == factoryPatches()[2]);
    const auto kept = filesNamed("patches-before-restore-*.xml");
    REQUIRE(kept.size() == 1);
    REQUIRE(kept[0].copyFileTo(PatchBank::file()));
    CHECK(PatchBank().written() == 3);
}
