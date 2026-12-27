#include "Library.h"
#include "Engine.h"

using juce::File; using juce::String; using juce::var;

static File settings (const String& name) { auto d = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("ciperki"); if (! d.isDirectory()) d.createDirectory(); return d.getChildFile (name); }
static File fileOf (const String& kind, const String& name) { return Library::folder (kind == "drum" ? "Drums" : "Kits").getChildFile (File::createLegalFileName (name.trim()).substring (0, 60) + ".ciperki"); }
static bool simple (const String& s) { return s.isNotEmpty() && s.length() < 24 && s.containsOnly ("abcdefghijklmnopqrstuvwxyz"); }

File Library::folder (const String& name) { auto d = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("ciperki").getChildFile (name); if (! d.isDirectory()) d.createDirectory(); return d; }

static var list()
{
    juce::Array<var> out; for (const char* kind : { "kit", "drum" }) for (const auto& f : Library::folder (String (kind) == "drum" ? "Drums" : "Kits").findChildFiles (File::findFiles, false, "*.ciperki"))
    {
        // the first few words of a file say what is in it, so the rest need not be read
        juce::FileInputStream in (f); if (! in.openedOk()) continue; juce::MemoryBlock head; in.readIntoMemoryBlock (head, 900); const auto text = String::fromUTF8 (static_cast<const char*> (head.getData()), (int) head.getSize()); const int cut = text.indexOf (",\"data\":"); const var info = cut > 0 ? juce::JSON::parse (text.substring (0, cut) + "}") : var();
        auto* o = new juce::DynamicObject(); o->setProperty ("kind", kind); o->setProperty ("name", f.getFileNameWithoutExtension()); o->setProperty ("tags", info["tags"].toString()); o->setProperty ("look", info["look"].toString()); out.add (var (o)); if (out.size() > 2000) return out;
    }
    return out;
}

var Library::answer (const String& q, const juce::Array<var>& a)
{
    const auto s = [&a] (int i) { return i < a.size() ? a.getReference (i).toString() : String(); };
    if (q == "list") return list();
    if (q == "load") return fileOf (s (0), s (1)).loadFileAsString();
    if (q == "save") return s (1).trim().isNotEmpty() && fileOf (s (0), s (1)).replaceWithText (s (2), false, false, "\n");
    if (q == "delete") { const auto f = fileOf (s (0), s (1)); return f.existsAsFile() && f.moveToTrash(); }                  // goes to the Recycle Bin
    if (q == "rename") { const auto f = fileOf (s (0), s (1)), t = fileOf (s (0), s (2)); return f.existsAsFile() && ! t.existsAsFile() && f.moveFileTo (t); }
    if (q == "get" && simple (s (0))) { const auto f = settings (s (0) + ".txt"); return f.existsAsFile() ? var (f.loadFileAsString()) : var(); }
    if (q == "set" && simple (s (0))) return settings (s (0) + ".txt").replaceWithText (s (1), false, false, "\n");
    if (q == "copy") { juce::SystemClipboard::copyTextToClipboard (s (0)); return true; }
    if (q == "paste") { const auto t = juce::SystemClipboard::getTextFromClipboard(); return t.startsWith ("ciperki") ? t : String(); }
    if (q == "reveal") { folder ("Kits").getParentDirectory().revealToUser(); return true; }
    if (q == "start")
    {
        const auto j = settings ("start.json"), b = settings ("start.bin"); if (s (0).isEmpty()) { j.deleteFile(); b.deleteFile(); return true; }
        juce::MemoryBlock m; if (a.size() > 1) if (auto* n = a.getReference (1).getArray()) for (auto& v : *n) { const auto f = (float) (double) v; m.append (&f, sizeof f); } return j.replaceWithText (s (0), false, false, "\n") && b.replaceWithData (m.getData(), m.getSize());
    }
    return var();
}

bool Library::startKit (String& json, std::vector<float>& f)
{
    const auto j = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("ciperki/start.json"), b = j.getSiblingFile ("start.bin"); if (! j.existsAsFile() || ! b.existsAsFile()) return false;
    juce::MemoryBlock m; const size_t least = (size_t) (cip::kPads * cip::kPadFlat2 + cip::kGlobFlat2 + cip::kParams2 + 2) * sizeof (float) /* a kit chosen in 0.2 still counts */; if (! b.loadFileAsData (m) || m.getSize() < least || m.getSize() > 200000) return false;
    f.resize (m.getSize() / sizeof (float)); std::memcpy (f.data(), m.getData(), f.size() * sizeof (float)); for (float v : f) if (! (std::abs (v) < 1.0e6f)) return false; json = j.loadFileAsString(); return json.isNotEmpty();
}
