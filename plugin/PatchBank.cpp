#include "plugin/PatchBank.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kVersion = 1;
constexpr const char* kCannotWrite = "CAN'T WRITE FILE";

juce::File usualFile() {
    auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    folder = folder.getChildFile("Application Support");
#endif
    return folder.getChildFile("Rack Eight/patches.xml");  // stays, whatever name the product gets
}

juce::File& chosenFile() {
    static juce::File chosen = usualFile();
    return chosen;
}

int slotNamed(const juce::String& name) {
    for (int slot = 0; slot < kPatches; ++slot)
        if (name == juce::String(slotName(slot)))
            return slot;
    return -1;
}

Patch patchFrom(const juce::XmlElement& xml) {
    Patch patch;
    patch.name = tidyName(xml.getStringAttribute("name").toStdString());
    const int pedal = xml.getIntAttribute("pedal");
    patch.pedal = pedal >= 0 && pedal <= static_cast<int>(kControls.size()) ? pedal : 0;
    const auto on = juce::StringArray::fromTokens(xml.getStringAttribute("on"), " ", "");
    for (size_t i = 0; i < patch.on.size(); ++i)
        patch.on[i] = on.contains(juce::String(i + 1));
    for (size_t i = 0; i < kControls.size(); ++i) {
        const auto& control = kControls[i];
        const double value = xml.getDoubleAttribute(control.id, control.start);
        if (!std::isnan(value))
            patch.values[i] = static_cast<float>(
                std::round(std::clamp(value, static_cast<double>(control.least), static_cast<double>(control.most))));
    }
    return patch;
}

void addPatch(juce::XmlElement& to, int slot, const Patch& patch) {
    auto* xml = to.createNewChildElement("PATCH");
    xml->setAttribute("slot", juce::String(slotName(slot)));
    xml->setAttribute("name", juce::String(patch.name));
    xml->setAttribute("pedal", patch.pedal);
    juce::StringArray on;
    for (size_t i = 0; i < patch.on.size(); ++i)
        if (patch.on[i])
            on.add(juce::String(i + 1));
    xml->setAttribute("on", on.joinIntoString(" "));
    for (size_t i = 0; i < kControls.size(); ++i)
        xml->setAttribute(kControls[i].id, juce::roundToInt(patch.values[i]));
}

// Puts a file aside under a name that says why and when.
bool setAside(const juce::File& file, const juce::String& why) {
    const auto name = "patches-" + why + juce::Time::getCurrentTime().formatted("-%Y-%m-%d-%H%M%S");
    return file.moveFileTo(file.getParentDirectory().getNonexistentChildFile(name, ".xml", false));
}

// Keeps other programs out for as long as it lives. Within one program, everything is stored on the message thread.
// Given a whole path, JUCE puts the lock's own file there. So each patch file has its own lock.
struct OnlyUs {
    juce::InterProcessLock lock{PatchBank::file().getFullPathName() + ".lock"};
    const bool ours = lock.enter(1000);
};

}  // namespace

juce::File PatchBank::file() { return chosenFile(); }
void PatchBank::useFile(const juce::File& other) { chosenFile() = other; }

PatchBank::Contents PatchBank::parse(const juce::File& from) {
    Contents contents;
    if (!from.existsAsFile())
        return contents;
    const auto xml = juce::parseXML(from);
    contents.damaged = xml == nullptr || !xml->hasTagName("PATCHES");
    if (contents.damaged)
        return contents;
    contents.newer = xml->getIntAttribute("version") > kVersion;
    for (const auto* each : xml->getChildWithTagNameIterator("PATCH"))
        if (const int slot = slotNamed(each->getStringAttribute("slot")); slot >= 0)
            contents.slots[static_cast<size_t>(slot)] = patchFrom(*each);
    return contents;
}

void PatchBank::remember(Contents contents) {
    known = std::move(contents);
    seenFile = file();
    seenTime = seenFile.getLastModificationTime();
    seenSize = seenFile.getSize();
}

// shortcut: file times count in whole seconds, so this misses another program's second change of the same length within
// one second. Watch the file if that ever matters. Storing always reads the file again, so nothing is lost.
void PatchBank::refresh() {
    const auto now = file();
    if (seenSize < 0 || now != seenFile || now.getLastModificationTime() != seenTime || now.getSize() != seenSize)
        remember(parse(now));
}

Patch PatchBank::read(int slot) {
    const juce::ScopedLock us(lock);
    refresh();
    const auto place = static_cast<size_t>(juce::jlimit(0, kPatches - 1, slot));
    return known.slots[place].value_or(factoryPatches()[place]);
}

int PatchBank::written() {
    const juce::ScopedLock us(lock);
    refresh();
    return static_cast<int>(std::count_if(known.slots.begin(), known.slots.end(), [](auto& slot) { return slot.has_value(); }));
}

bool PatchBank::damaged() {
    const juce::ScopedLock us(lock);
    refresh();
    return known.damaged;
}

juce::Result PatchBank::write(int slot, const Patch& patch) {
    const juce::ScopedLock us(lock);
    const OnlyUs program;
    if (!program.ours)
        return juce::Result::fail("FILE IS BUSY");
    const auto target = file();
    auto contents = parse(target);
    if (contents.newer)
        return juce::Result::fail("NEEDS NEWER APP");
    if (target.isDirectory() || (target.exists() && !target.hasWriteAccess()) || !target.getParentDirectory().createDirectory())
        return juce::Result::fail(kCannotWrite);
    if (contents.damaged && !setAside(target, "damaged"))
        return juce::Result::fail(kCannotWrite);
    contents.damaged = false;
    contents.slots[static_cast<size_t>(juce::jlimit(0, kPatches - 1, slot))] = patch;

    juce::XmlElement xml("PATCHES");
    xml.setAttribute("version", kVersion);
    for (int i = 0; i < kPatches; ++i)
        if (const auto& own = contents.slots[static_cast<size_t>(i)])
            addPatch(xml, i, *own);
    if (!xml.writeTo(target))  // through a temporary file, so the old one stays whole until the new one is
        return juce::Result::fail(kCannotWrite);
    remember(std::move(contents));
    return juce::Result::ok();
}

juce::Result PatchBank::restoreFactory() {
    const juce::ScopedLock us(lock);
    const OnlyUs program;
    if (!program.ours)
        return juce::Result::fail("FILE IS BUSY");
    if (file().existsAsFile() && !setAside(file(), "before-restore"))
        return juce::Result::fail(kCannotWrite);
    refresh();
    return juce::Result::ok();
}
