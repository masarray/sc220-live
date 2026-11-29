#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <memory>

namespace askp::live {
// Local session schema. Exactly six positional records; explicit empty differs
// from an absent legacy session. Binary state is bounded before decoding.
struct FxSessionState final
{
    static constexpr int slots = 6;
    static constexpr std::size_t maxStateBytes = 8u * 1024u * 1024u;
    static constexpr int maxEncodedChars = 12 * 1024 * 1024;
    static constexpr int maxDocumentChars = 73 * 1024 * 1024;

    static std::unique_ptr<juce::XmlElement> emptyRecord (int index)
    {
        auto node = std::make_unique<juce::XmlElement> ("FX");
        node->setAttribute ("index", index);
        node->setAttribute ("kind", "empty");
        return node;
    }

    static bool decode (const juce::XmlElement& node, juce::MemoryBlock& state)
    {
        const auto encoded = node.getStringAttribute ("state");
        if (encoded.length() > maxEncodedChars) return false;
        juce::MemoryOutputStream output;
        if (encoded.isNotEmpty() && ! juce::Base64::convertFromBase64 (output, encoded))
            return false;
        if (output.getDataSize() > maxStateBytes) return false;
        state = output.getMemoryBlock();
        return true;
    }

    static bool valid (const juce::XmlElement* root)
    {
        if (root == nullptr || ! root->hasTagName ("SC220FxRack")
            || root->getStringAttribute ("version") != "1") return false;
        std::array<bool, slots> seen {};
        for (auto* node = root->getFirstChildElement(); node; node = node->getNextElement())
        {
            const int index = node->getIntAttribute ("index", -1);
            if (! node->hasTagName ("FX") || index < 0 || index >= slots
                || node->getStringAttribute ("index") != juce::String (index)
                || seen[static_cast<std::size_t> (index)]) return false;
            seen[static_cast<std::size_t> (index)] = true;
            const auto kind = node->getStringAttribute ("kind");
            if (kind == "empty") continue;
            if (kind != "bundle" && kind != "external") return false;
            if (node->getStringAttribute ("path").isEmpty()
                || node->getStringAttribute ("uid") != juce::String (node->getIntAttribute ("uid"))
                || node->getStringAttribute ("state").length() > maxEncodedChars) return false;
            if (kind == "bundle")
            {
                const auto name = node->getStringAttribute ("path");
                if (name != "ArSonEQ" && name != "ArSonComp" && name != "ArSonVerb") return false;
            }
            else if (! juce::File::isAbsolutePath (node->getStringAttribute ("path"))) return false;
        }
        for (bool present : seen) if (! present) return false;
        return true;
    }

    static const juce::XmlElement* find (const juce::XmlElement& root, int index)
    {
        for (auto* node = root.getFirstChildElement(); node; node = node->getNextElement())
            if (node->getIntAttribute ("index", -1) == index) return node;
        return nullptr;
    }
};
}
