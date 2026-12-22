#pragma once
// Squelchmoth - the direct line to the Claude desktop app on the same computer.
//
// The Claude desktop app can start a small program and talk to it directly (no public link, no account, no address
// that changes). Squelchmoth ships that program (sqmcp, see tools/sqmcp) and this file registers it in the Claude
// desktop app's own settings file, once. After that the Claude desktop app finds Squelchmoth by itself every time,
// and can open it when it is closed.

#if ! JUCE_WINDOWS
 #include <sys/stat.h>
#endif

namespace LocalLink
{
    /** The bridge program shipped with the app. */
    inline juce::File helper()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources/sqmcp");
       #elif JUCE_WINDOWS
        return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("sqmcp.exe");
       #else
        return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("sqmcp");
       #endif
    }

    /** What the bridge starts when Claude asks for Squelchmoth and it is closed. */
    inline juce::File appToOpen()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::currentApplicationFile);
       #else
        return juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #endif
    }

    /** Holds this computer's control address. The bridge reads it each time, so a new secret needs no new setup. */
    inline juce::File linkFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Squelchmoth").getChildFile ("local-link.txt");
    }

    inline void writeLinkFile (const juce::String& localUrl)
    {
        auto f = linkFile();
        if (f.loadFileAsString().trim() == localUrl) return;
        f.getParentDirectory().createDirectory();
        f.replaceWithText (localUrl + "\n");
       #if ! JUCE_WINDOWS
        f.setExecutePermission (false);
        chmod (f.getFullPathName().toRawUTF8(), 0600);       // it holds the secret: this user only
       #endif
    }

    /** Every place a Claude desktop app keeps its settings on this computer (the folder exists only when it is installed). */
    inline juce::Array<juce::File> claudeFolders()
    {
        juce::Array<juce::File> out;
       #if JUCE_MAC
        out.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Application Support/Claude"));
       #elif JUCE_WINDOWS
        out.add (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Claude"));
        // the Store build keeps its own copy under Packages
        auto local = juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {}));
        if (local.isDirectory())
            for (auto& pkg : local.getChildFile ("Packages").findChildFiles (juce::File::findDirectories, false, "*Claude*"))
                if (auto d = pkg.getChildFile ("LocalCache").getChildFile ("Roaming").getChildFile ("Claude"); d.isDirectory())
                    out.add (d);
       #else
        out.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".config/Claude"));
       #endif
        return out;
    }

    inline constexpr const char* entryName = "squelchmoth";

    /** The entry this app writes: start the bridge, pointed at the address file and at this app. */
    inline juce::var entry()
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("command", helper().getFullPathName());
        juce::Array<juce::var> args { "--link-file", linkFile().getFullPathName(), "--app", appToOpen().getFullPathName() };
        o->setProperty ("args", args);
        return juce::var (o);
    }

    /** Adds (or refreshes) Squelchmoth in one settings file, keeping everything else in it. Empty = done; otherwise why not. */
    inline juce::String addTo (const juce::File& config, const juce::var& what)
    {
        juce::var root;
        if (config.existsAsFile() && config.getSize() > 0)
        {
            if (juce::JSON::parse (config.loadFileAsString(), root).failed() || ! root.isObject())
                return "its settings file could not be read as it stands, so it was left alone (" + config.getFullPathName() + ")";
            auto keep = config.getSiblingFile (config.getFileName() + ".before-squelchmoth");
            if (! keep.existsAsFile()) config.copyFileTo (keep);
        }
        if (! root.isObject()) root = juce::var (new juce::DynamicObject());

        auto servers = root["mcpServers"];
        if (! servers.isObject()) { servers = juce::var (new juce::DynamicObject()); root.getDynamicObject()->setProperty ("mcpServers", servers); }
        servers.getDynamicObject()->setProperty (entryName, what);

        if (! config.replaceWithText (juce::JSON::toString (root) + "\n"))
            return "its settings file could not be written (" + config.getFullPathName() + ")";
        return {};
    }

    inline bool isIn (const juce::File& config)
    {
        if (! config.existsAsFile()) return false;
        auto e = juce::JSON::parse (config.loadFileAsString())["mcpServers"][entryName];
        return e.isObject() && juce::File::isAbsolutePath (e["command"].toString()) && juce::File (e["command"].toString()).existsAsFile();
    }

    inline void removeFrom (const juce::File& config)
    {
        if (! config.existsAsFile()) return;
        juce::var root;
        if (juce::JSON::parse (config.loadFileAsString(), root).failed() || ! root.isObject()) return;
        if (auto* s = root["mcpServers"].getDynamicObject(); s != nullptr && s->hasProperty (entryName))
        {
            s->removeProperty (entryName);
            config.replaceWithText (juce::JSON::toString (root) + "\n");
        }
    }

    /** True when the Claude desktop app on this computer already knows Squelchmoth. */
    inline bool registered()
    {
        for (auto& d : claudeFolders())
            if (isIn (d.getChildFile ("claude_desktop_config.json"))) return true;
        return false;
    }

    inline bool claudeDesktopInstalled()
    {
        for (auto& d : claudeFolders()) if (d.isDirectory()) return true;
        return false;
    }

    /** If Squelchmoth is registered but was moved or re-installed somewhere else since, point the entry at where it is now. */
    inline void refreshIfMoved()
    {
        if (! helper().existsAsFile()) return;
        for (auto& d : claudeFolders())
        {
            auto config = d.getChildFile ("claude_desktop_config.json");
            if (! config.existsAsFile()) continue;
            auto e = juce::JSON::parse (config.loadFileAsString())["mcpServers"][entryName];
            if (e.isObject() && juce::JSON::toString (e, true) != juce::JSON::toString (entry(), true))
                addTo (config, entry());
        }
    }

    /** Registers Squelchmoth with every Claude desktop app found. Returns what to tell the user; ok says whether it worked. */
    inline juce::String registerWithClaudeDesktop (bool& ok)
    {
        ok = false;
        if (! helper().existsAsFile())
            return "The direct-line program (sqmcp) is missing from this copy of Squelchmoth. Install Squelchmoth again and it will be there.";
        if (! claudeDesktopInstalled())
            return "The Claude desktop app was not found on this computer.\n\nGet it from claude.ai/download, open it once and sign in, then press this button again.";

       #if JUCE_MAC
        // a copy that came from a download carries a "from the internet" mark; clear it on the bridge so another app may start it
        { juce::ChildProcess p; if (p.start (juce::StringArray { "/usr/bin/xattr", "-d", "com.apple.quarantine", helper().getFullPathName() })) p.waitForProcessToFinish (3000); }
       #endif
        juce::StringArray problems; int done = 0;
        for (auto& d : claudeFolders())
        {
            if (! d.isDirectory()) continue;
            auto why = addTo (d.getChildFile ("claude_desktop_config.json"), entry());
            if (why.isEmpty()) ++done; else problems.add (why);
        }
        if (done == 0) return "The Claude desktop app is installed, but " + problems.joinIntoString ("; ") + ".";
        ok = true;
        return "Done. Squelchmoth is now part of the Claude desktop app on this computer.\n\n"
               "1. Quit the Claude desktop app completely and open it again (one time).\n"
               "2. In a chat, ask: \"Use Squelchmoth: what is in my session?\"\n\n"
               "That is all, for good. No link to paste, no account, no address that changes. "
               "It works through your normal Claude sign-in: no API key and no Console. "
               "When Squelchmoth is closed, Claude can open it for you.";
    }
}
