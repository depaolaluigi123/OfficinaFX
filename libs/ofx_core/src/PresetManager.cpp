#include <ofx/core/PresetManager.h>

namespace ofx::core
{
namespace
{
    constexpr const char* kExtension = ".ofxpreset";
}

PresetManager::PresetManager (APVTS& state, const juce::String& name, std::vector<FactoryPreset> factoryPresets)
    : apvts (state), pluginName (name), factory (std::move (factoryPresets))
{
    refreshUserPresets();
}

juce::File PresetManager::getUserFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("OfficinaFX")
        .getChildFile (pluginName);
}

void PresetManager::refreshUserPresets()
{
    userFiles.clear();
    const auto folder = getUserFolder();
    if (folder.isDirectory())
        userFiles = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension);

    struct Sorter
    {
        static int compareElements (const juce::File& a, const juce::File& b)
        {
            return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension());
        }
    } sorter;
    userFiles.sort (sorter);
}

juce::StringArray PresetManager::getAllNames() const
{
    juce::StringArray names;
    for (const auto& p : factory)
        names.add (p.name);
    for (const auto& f : userFiles)
        names.add (f.getFileNameWithoutExtension());
    return names;
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (kPresetProperty).toString();
}

int PresetManager::getCurrentIndex() const
{
    return getAllNames().indexOf (getCurrentName());
}

void PresetManager::applyValues (const std::vector<std::pair<juce::String, float>>& values)
{
    // Start from the defaults so that a preset only has to list what differs.
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! excluded.contains (ranged->paramID))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [id, value] : values)
        if (! excluded.contains (id))
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
}

std::vector<std::pair<juce::String, float>> PresetManager::readPresetFile (const juce::File& file)
{
    std::vector<std::pair<juce::String, float>> values;
    if (auto xml = juce::parseXML (file))
        if (xml->hasTagName ("OfxPreset"))
            for (auto* e : xml->getChildWithTagNameIterator ("Param"))
                values.emplace_back (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
    return values;
}

bool PresetManager::loadPreset (int index)
{
    const int numFactory = (int) factory.size();
    juce::String name;

    if (index >= 0 && index < numFactory)
    {
        applyValues (factory[(size_t) index].values);
        name = factory[(size_t) index].name;
    }
    else if (index >= numFactory && index < numFactory + userFiles.size())
    {
        const auto& file = userFiles.getReference (index - numFactory);
        const auto values = readPresetFile (file);
        if (values.empty())
            return false;
        applyValues (values);
        name = file.getFileNameWithoutExtension();
    }
    else
        return false;

    apvts.state.setProperty (kPresetProperty, name, nullptr);
    return true;
}

bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto safeName = juce::File::createLegalFileName (name.trim());
    if (safeName.isEmpty())
        return false;

    const auto folder = getUserFolder();
    if (! folder.createDirectory().wasOk())
        return false;

    juce::XmlElement root ("OfxPreset");
    root.setAttribute ("plugin", pluginName);
    root.setAttribute ("name", safeName);

    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! excluded.contains (ranged->paramID))
            {
                auto* e = root.createNewChildElement ("Param");
                e->setAttribute ("id", ranged->paramID);
                e->setAttribute ("value", (double) ranged->convertFrom0to1 (ranged->getValue()));
            }

    if (! root.writeTo (folder.getChildFile (safeName + kExtension)))
        return false;

    apvts.state.setProperty (kPresetProperty, safeName, nullptr);
    refreshUserPresets();
    return true;
}

void PresetManager::step (int delta)
{
    const int total = getAllNames().size();
    if (total == 0)
        return;

    int current = getCurrentIndex();
    if (current < 0)
        current = delta > 0 ? -1 : 0;
    loadPreset (((current + delta) % total + total) % total);
}
} // namespace ofx::core
