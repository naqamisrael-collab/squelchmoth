// SQUELCHMOTH - a Tracktion Engine powered DAW with a built-in Claude control server.

#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include "httplib.h"   // winsock2 must come before windows.h
#endif
#include <JuceHeader.h>
// Shortcut names in UI text: Cmd / Opt on the Mac, Ctrl / Alt on Windows and Linux.
#if JUCE_MAC
 #define SQ_CMD "Cmd"
 #define SQ_OPT "Opt"
 #define SQ_FILE_BROWSER_SHOW "Show file in Finder"
 #define SQ_FILE_BROWSER_SHOW_SESSION "Show session file in Finder"
#else
 #define SQ_FILE_BROWSER_SHOW "Show file in Explorer"
 #define SQ_FILE_BROWSER_SHOW_SESSION "Show session file in Explorer"
 #define SQ_CMD "Ctrl"
 #define SQ_OPT "Alt"
#endif
#if JUCE_MAC
 #include <crt_externs.h>
 #include <cstring>
 // Helper copies of this program (the plug-in scanner, the command-line modes) must never show a second Squelchmoth icon
 // in the Dock. Waiting until the app object exists is too late: the icon is already there and only disappears a moment
 // later, once per scanned plug-in. So the process is marked as a background helper here, before anything else runs.
 namespace
 {
     struct HelperHasNoDockIcon
     {
         HelperHasNoDockIcon()
         {
             const int argc = *_NSGetArgc(); char** argv = *_NSGetArgv();
             for (int i = 1; i < argc; ++i)
                 for (auto* key : { "PluginScan", "--selftest", "--preset-audit", "--render-faces", "--cpu-bench", "--site-shots", "--voice-demo", "--make-", "--check-key", "--dump-catalog" })
                     if (argv[i] != nullptr && std::strstr (argv[i], key) != nullptr) { juce::Process::setDockIconVisible (false); return; }
         }
     };
     static HelperHasNoDockIcon helperHasNoDockIcon;
 }
#endif
#if JUCE_MAC || JUCE_LINUX
 #include <unistd.h>
 #include <cstdlib>
 #include <cstring>
 #include <string>
 #if JUCE_MAC
  #include <mach-o/dyld.h>
 #endif
 // 2.70.5 the memory watch (MemoryWatch.h). When its flag file is there, the program starts over in place with the
 // environment the system's memory store reads at start-up - before any window, any thread or any plug-in exists.
 namespace
 {
     void startInMemoryWatchIfAsked (int argc, char** argv)
     {
         if (std::getenv ("SQUELCH_MEMORY_WATCH") != nullptr || argv == nullptr) return;
         for (int i = 1; i < argc; ++i)
             for (auto* key : { "PluginScan", "--selftest", "--preset-audit", "--render-faces", "--cpu-bench", "--site-shots", "--voice-demo", "--make-", "--check-key", "--dump-catalog" })
                 if (argv[i] != nullptr && std::strstr (argv[i], key) != nullptr) return;      // helper copies and command-line modes are never watched
         const char* home = std::getenv ("HOME"); if (home == nullptr) return;
        #if JUCE_MAC
         const std::string flag = std::string (home) + "/Library/Application Support/Squelchmoth/memory-watch.flag";
         char path[4096] {}; uint32_t size = sizeof (path) - 1; if (_NSGetExecutablePath (path, &size) != 0) return;
        #else
         const std::string flag = std::string (home) + "/Squelchmoth/memory-watch.flag";      // where the settings file lives on Linux
         char path[4096] {}; const auto n = readlink ("/proc/self/exe", path, sizeof (path) - 1); if (n <= 0) return;
        #endif
         if (access (flag.c_str(), F_OK) != 0) return;
         unlink (flag.c_str());                   // 2.70.6 one run only: whatever happens in the watched run, the next start is a normal one
         setenv ("SQUELCH_MEMORY_WATCH", "1", 1);
         setenv ("MallocNanoZone", "0", 1);       // small blocks go to the store whose free lists carry checksums and can be checked
         setenv ("MallocScribble", "1", 1);       // freed memory is filled, so a late use of it shows
         execv (path, argv);                      // only returns if it could not start over: then this run is a normal one
         unsetenv ("SQUELCH_MEMORY_WATCH");
     }
    #if JUCE_MAC
     struct MemoryWatchStart { MemoryWatchStart() { startInMemoryWatchIfAsked (*_NSGetArgc(), *_NSGetArgv()); } };
     static MemoryWatchStart memoryWatchStart;
    #else
     __attribute__ ((constructor)) void memoryWatchStart (int argc, char** argv, char**) { startInMemoryWatchIfAsked (argc, argv); }
    #endif
 }
#endif
#include "StereoPan.h"
#include "Analyzer.h"
#include "MainComponent.h"
#include "Licence.h"
#include "LoadNote.h"
#include "SelfTest.h"

class SquelchmothApp : public juce::JUCEApplication,
                       private juce::Timer
{
public:
    const juce::String getApplicationName() override       { return "Squelchmoth"; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    // Plugin-scan child processes and the self-test are extra copies of this binary, so they must be allowed.
    bool moreThanOneInstanceAllowed() override
    {
        auto cl = getCommandLineParameters();
        return cl.contains ("--selftest") || cl.contains ("--preset-audit") || cl.contains ("--render-faces") || cl.contains ("--cpu-bench") || cl.contains ("--site-shots") || cl.contains ("--voice-demo") || cl.contains ("--make-") || cl.contains ("--check-key") || cl.contains ("--dump-catalog") || cl.contains ("PluginScan");
    }

   #if JUCE_MAC
    /** 2.70.9: a copy opened straight from its download folder is a different program to the Dock than the copy in
        Applications - each folder it has been opened from shows as its own Squelchmoth icon among the recent programs
        (three of them on the owner's Mac after three test builds). So a copy that is not in Applications says so once
        and offers to run the installer that came with it, which replaces the copy in Applications and opens that. */
    static juce::File installerNearThisCopy()
    {
        auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        auto beside = app.getSiblingFile ("Install Squelchmoth.app");
        if (beside.isDirectory()) return beside;
        // opened by macOS from a read-only stand-in of the download: look where downloads are unzipped, newest first
        juce::File best; juce::Time bestTime;
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
        auto consider = [&] (const juce::File& folder)
        {
            const auto f = folder.getChildFile ("Install Squelchmoth.app");
            if (f.isDirectory() && folder.getChildFile ("Squelchmoth.app").isDirectory() && (best == juce::File() || f.getLastModificationTime() > bestTime)) { best = f; bestTime = f.getLastModificationTime(); }
        };
        for (auto* sub : { "Downloads", "Desktop", "Documents" })       // the unzipped folder, or a folder holding it: two levels, no deeper
            for (const auto& d1 : juce::RangedDirectoryIterator (home.getChildFile (sub), false, "*", juce::File::findDirectories))
            {
                consider (d1.getFile());
                if (d1.getFile().getFileName().containsIgnoreCase ("squelchmoth"))
                    for (const auto& d2 : juce::RangedDirectoryIterator (d1.getFile(), false, "*", juce::File::findDirectories))
                        consider (d2.getFile());
            }
        return best;
    }
    void offerToInstallIfRunFromElsewhere()
    {
        const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const auto path = app.getFullPathName();
        const auto userApps = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications").getFullPathName() + "/";
        if (! path.endsWithIgnoreCase (".app") || path.startsWith ("/Applications/") || path.startsWith (userApps)) return;
        session->log.add ("Squelchmoth", "This copy is not in Applications: it shows as its own icon in the Dock. Install Squelchmoth (in the folder it came in) puts it there.", false);
        if (props->getBoolValue ("mac_installOfferDeclined_" + juce::String (ProjectInfo::versionString).replaceCharacter ('.', '_'), false)) return;
        juce::Timer::callAfterDelay (2500, [this]
        {
            const auto installer = installerNearThisCopy();
            const auto v = juce::String (ProjectInfo::versionString);
            if (! installer.isDirectory())
            {
                Ui::message (juce::MessageBoxIconType::InfoIcon, "Squelchmoth " + v + " is not in Applications",
                             "This copy was opened straight from the folder it was unzipped into. Each copy opened that way shows as its own Squelchmoth icon in the Dock.\n\n"
                             "To have one Squelchmoth: quit, then open \"Install Squelchmoth\" in that folder. It replaces the copy in Applications and keeps your sessions, settings and licence.");
                return;
            }
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Install Squelchmoth " + v + " in Applications?",
                "This copy was opened straight from the folder it was unzipped into. Each copy opened that way shows as its own Squelchmoth icon in the Dock.\n\n"
                "Install puts this version in Applications (replacing the older one there), keeps your sessions, settings and licence, and opens it from there.",
                "Install", "Not now", nullptr,
                juce::ModalCallbackFunction::create ([this, installer, v] (int r)
                {
                    if (r != 1) { props->setValue ("mac_installOfferDeclined_" + v.replaceCharacter ('.', '_'), true); props->saveIfNeeded(); return; }
                    if (session != nullptr && session->edit != nullptr && session->savingAllowed()) session->save();
                    installer.startAsProcess();      // it asks once, closes this copy, replaces the one in Applications and offers to open it
                }));
        });
    }
   #endif

    void initialise (const juce::String& commandLine) override
    {
       #if JUCE_MAC
        // Plug-in scanning and the command-line modes are extra copies of this binary: on macOS each would
        // otherwise add its own Squelchmoth icon to the Dock next to the real app.
        if (commandLine.contains ("PluginScan") || commandLine.contains ("--selftest") || commandLine.contains ("--preset-audit") || commandLine.contains ("--render-faces") || commandLine.contains ("--cpu-bench") || commandLine.contains ("--site-shots") || commandLine.contains ("--voice-demo")
            || commandLine.contains ("--make-") || commandLine.contains ("--check-key") || commandLine.contains ("--dump-catalog"))
            juce::Process::setDockIconVisible (false);
       #endif
        // Out-of-process plugin scanning re-launches this binary with special arguments.
        if (te::PluginManager::startChildProcessPluginScan (commandLine))
            return;

        if (commandLine.contains ("--make-keypair"))
        {
            juce::RSAKey pub, priv;
            juce::RSAKey::createKeyPair (pub, priv, 2048);
            std::cout << "PUBLIC  " << pub.toString() << "\nPRIVATE " << priv.toString() << "\n";
            quit();
            return;
        }

        if (commandLine.contains ("--make-licence"))
        {
            // Squelchmoth --make-licence "<private key>" "<name>" "<email>"
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            auto i = -1;
            for (int k = 0; k < args.size(); ++k) if (args[k] == "--make-licence") i = k;
            if (i < 0 || i + 3 >= args.size() + 0) { std::cout << "usage: --make-licence <privateKey> <name> <email>\n"; setApplicationReturnValue (1); quit(); return; }
            std::cout << Licence::makeKey (args[i + 1].text, args[i + 2].text, args[i + 3].text) << "\n";
            quit();
            return;
        }

        if (commandLine.contains ("--check-key"))
        {
            // Squelchmoth --check-key <SQM2-...> : verify a store key against the shipped store public key (no activation, nothing stored)
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            int ok = 0, bad = 0;
            for (int k = 0; k < args.size(); ++k)
                if (args[k].text.startsWith ("SQM2-"))
                {
                    juce::String product, serial;
                    const bool v = Licence::verifyStoreKey (args[k].text, product, serial) && ! Licence::revokedSerials().contains (serial);
                    std::cout << (v ? "VALID   " : (Licence::revokedSerials().contains (serial) ? "REVOKED " : "INVALID ")) << product << " serial " << serial << "\n";
                    (v ? ok : bad)++;
                }
            std::cout << ok << " valid, " << bad << " invalid\n";
            setApplicationReturnValue (bad == 0 && ok > 0 ? 0 : 1);
            quit();
            return;
        }

        if (commandLine.contains ("--dump-catalog"))
        {
            // Squelchmoth --dump-catalog out.json   (every Signature plug-in with its type, category and preset names; tooling)
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            juce::File out;
            for (int i = 0; i < args.size(); ++i) if (args[i].text == "--dump-catalog" && i + 1 < args.size()) out = juce::File (args[i + 1].text.unquoted());
            juce::Array<juce::var> arr;
            for (auto& e : Signature::entries())
            {
                auto* o = new juce::DynamicObject(); o->setProperty ("name", e.name); o->setProperty ("type", e.type); o->setProperty ("category", e.category);
                juce::Array<juce::var> ps; for (auto& pr : e.presets) ps.add (juce::String (pr.name)); o->setProperty ("presets", ps);
                arr.add (juce::var (o));
            }
            const auto txt = juce::JSON::toString (juce::var (arr));
            if (out != juce::File()) out.replaceWithText (txt); else std::cout << txt << "\n";
            setApplicationReturnValue (0); quit(); return;
        }

        if (commandLine.contains ("--preset-audit"))
        {
            // Squelchmoth --preset-audit [report.md] [--only "Plug-in Name,Other Name"]
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            SelfTestMode::presetAuditOnly = true;
            for (int i = 0; i < args.size(); ++i)
            {
                if (args[i].text == "--preset-audit" && i + 1 < args.size() && ! args[i + 1].text.startsWith ("--")) SelfTestMode::reportPath = args[i + 1].text.unquoted();
                if (args[i].text == "--only" && i + 1 < args.size()) SelfTestMode::only = juce::StringArray::fromTokens (args[i + 1].text.unquoted(), ",", "\"");
            }
            for (auto& o : SelfTestMode::only) o = o.trim();
            setApplicationReturnValue (runSelfTest());
            quit();
            return;
        }

        if (commandLine.contains ("--voice-demo"))
        {
            // Squelchmoth --voice-demo DIR   (the four voice plug-ins played and bounced to WAV files to listen to)
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            SelfTestMode::voiceDemo = true;
            for (int i = 0; i + 1 < args.size(); ++i) if (args[i].text == "--voice-demo") SelfTestMode::facesDir = args[i + 1].text.unquoted();
            setApplicationReturnValue (runSelfTest());
            quit();
            return;
        }
        if (commandLine.contains ("--site-shots"))
        {
            // Squelchmoth --site-shots DIR   (website screenshots of real app views with real content, drawn offscreen)
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            SelfTestMode::siteShots = true;
            for (int i = 0; i + 1 < args.size(); ++i) if (args[i].text == "--site-shots") SelfTestMode::facesDir = args[i + 1].text.unquoted();
            setApplicationReturnValue (runSelfTest());
            quit();
            return;
        }

        if (commandLine.contains ("--cpu-bench"))
        {
            auto args = juce::ArgumentList ("Squelchmoth", commandLine); SelfTestMode::cpuBench = true;
            for (int i = 0; i < args.size(); ++i)
            {
                if (args[i].text == "--cpu-bench" && i + 1 < args.size() && ! args[i + 1].text.startsWith ("--")) SelfTestMode::facesDir = args[i + 1].text.unquoted();
                if (args[i].text == "--only" && i + 1 < args.size()) SelfTestMode::only = juce::StringArray::fromTokens (args[i + 1].text.unquoted(), ",", "\"");
            }
            for (auto& o : SelfTestMode::only) o = o.trim();
            setApplicationReturnValue (runSelfTest()); quit(); return;
        }
        if (commandLine.contains ("--render-faces"))
        {
            // Squelchmoth --render-faces [dir] [--only "Plug-in Name,Other Name"]   (design QA: every face to a PNG)
            auto args = juce::ArgumentList ("Squelchmoth", commandLine);
            SelfTestMode::renderFaces = true;
            for (int i = 0; i < args.size(); ++i)
            {
                if (args[i].text == "--render-faces" && i + 1 < args.size() && ! args[i + 1].text.startsWith ("--")) SelfTestMode::facesDir = args[i + 1].text.unquoted();
                if (args[i].text == "--face-preset" && i + 1 < args.size()) SelfTestMode::facePreset = args[i + 1].text.unquoted();
                if (args[i].text == "--only" && i + 1 < args.size()) SelfTestMode::only = juce::StringArray::fromTokens (args[i + 1].text.unquoted(), ",", "\"");
            }
            for (auto& o : SelfTestMode::only) o = o.trim();
            setApplicationReturnValue (runSelfTest());
            quit();
            return;
        }

        if (commandLine.contains ("--selftest"))
        {
            setApplicationReturnValue (runSelfTest());
            quit();
            return;
        }

        juce::PropertiesFile::Options opts;
        opts.applicationName = "Squelchmoth";
        opts.filenameSuffix = ".settings";
        opts.folderName = "Squelchmoth";
        opts.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (opts);
        Prefs::file() = props.get();
        Theme::load (*props);
        licence = std::make_unique<Licence> (*props);
        // crash protection: learn what happened last time before anything (or any plug-in) is loaded
        CrashGuard::begin (props->getFile().getParentDirectory(), juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown());
        MemoryWatch::begin();      // 2.70.5: does nothing unless this run was started in watch mode
        HangWatch::begin();        // 2.70.6: a freeze writes down where it is
        te::pluginLifetimeNote() = [] (const juce::String& what) { CrashGuard::note (what); LoadNote::heard (what); };      // 2.70.7: every third-party instance made, let go and deleted, in the trail

        auto ui = std::make_unique<SquelchmothUIBehaviour>();
        auto* uiRaw = ui.get();
        engine = std::make_unique<te::Engine> ("Squelchmoth", std::move (ui), std::make_unique<SquelchmothEngineBehaviour>());
        engine->getPluginManager().initialiseAirWindows();
        engine->getPluginManager().createBuiltInType<te::ImpulseResponsePlugin>();   // Cavern IR (convolution)
        engine->getPluginManager().createBuiltInType<te::ToneGeneratorPlugin>();     // signal generator for the mastering page
        engine->getPluginManager().createBuiltInType<SqStereoPanPlugin>();           // hidden dual panner
        engine->getPluginManager().createBuiltInType<SqMonoSumPlugin>();             // hidden: makes mono tracks mono
        engine->getPluginManager().createBuiltInType<SqMuteAutoPlugin>();            // hidden: the Mute automation lane
        engine->getPluginManager().createBuiltInType<SqExternalFxPlugin>();          // 1.12: hardware insert
        engine->getPluginManager().createBuiltInType<SqAnalyzerPlugin>();            // mastering meter tap
        engine->getPluginManager().createBuiltInType<SqStripTapPlugin>();            // console strip meters (RMS / LUFS)
        engine->getPluginManager().createBuiltInType<Sq808Plugin>();                 // Moth 808
        engine->getPluginManager().createBuiltInType<SqBlossomPlugin>();             // Blossom physical-model strings
        engine->getPluginManager().createBuiltInType<SqSynth::SqMothsynth2Plugin>(); // 1.8 instrument shelf
        engine->getPluginManager().createBuiltInType<SqSynth::SqVenomPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqSimMothPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqMiniMothPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqThumpPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqDial10Plugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqHexwingPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqToxinPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqLanternPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqLanternExoPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqLarvaBassPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqSylphPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqSwarmChoirPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqMimicPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqThornBassPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqCarapacePlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqLiveDrumSynthPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqDrumPadModelPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqThumpLivePlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqChrysalis2Plugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqChrysalisSFPlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqMandiblePlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqMandibleLitePlugin>();
        engine->getPluginManager().createBuiltInType<SqSynth::SqPollenPlugin>();
        engine->getPluginManager().createBuiltInType<SqTimeWeaverPlugin>();
        engine->getPluginManager().createBuiltInType<SqLarvaFilterPlugin>();
        engine->getPluginManager().createBuiltInType<SqApexTriadPlugin>();
        engine->getPluginManager().createBuiltInType<SqRackChannelPlugin>();
        engine->getPluginManager().createBuiltInType<SqHivePadsPlugin>();           // Hive Pads pad sampler         // Channel Settings (MIDI, slot 0 of rack tracks)
        engine->getPluginManager().createBuiltInType<SqTunePlugin>();                // Moth Tune vocal tuner
        engine->getPluginManager().createBuiltInType<SqTuneFxPlugin>();              // Moth Tune FX
        engine->getPluginManager().createBuiltInType<SqApexDynamicsPlugin>();        // Apex Series
        engine->getPluginManager().createBuiltInType<SqApexLimiterPlugin>();
        engine->getPluginManager().createBuiltInType<SqApexMultibandPlugin>();
        engine->getPluginManager().createBuiltInType<SqApexSubPlugin>();
        engine->getPluginManager().createBuiltInType<SqAuroraPlugin>();
        engine->getPluginManager().createBuiltInType<SqOptoPlugin>();
        engine->getPluginManager().createBuiltInType<SqPulseEqPlugin>();
        engine->getPluginManager().createBuiltInType<SqOilCanPlugin>();
        engine->getPluginManager().createBuiltInType<SqLadderPlugin>();
        engine->getPluginManager().createBuiltInType<SqCinderPlugin>();             // 1.11 Color & Space
        engine->getPluginManager().createBuiltInType<SqWingbeatPlugin>();
        engine->getPluginManager().createBuiltInType<SqWingbeatJrPlugin>();
        engine->getPluginManager().createBuiltInType<SqFoilPlatePlugin>();
        engine->getPluginManager().createBuiltInType<SqFoilPlateLitePlugin>();
        engine->getPluginManager().createBuiltInType<SqRadiantPlugin>();
        engine->getPluginManager().createBuiltInType<SqRadiantPrePlugin>();
        engine->getPluginManager().createBuiltInType<SqMawPlugin>();
        engine->getPluginManager().createBuiltInType<SqMawLitePlugin>();
        engine->getPluginManager().createBuiltInType<SqVellumPlugin>();
        engine->getPluginManager().createBuiltInType<SqSpectraEqPlugin>();
        engine->getPluginManager().createBuiltInType<SqTorqueCompPlugin>();
        engine->getPluginManager().createBuiltInType<SqSummitLimiterPlugin>();
        engine->getPluginManager().createBuiltInType<SqAtriumVerbPlugin>();
        engine->getPluginManager().createBuiltInType<SqApexMB2Plugin>();
        engine->getPluginManager().createBuiltInType<SqSibylDeEssPlugin>();
        engine->getPluginManager().createBuiltInType<SqPortcullisGatePlugin>();
        engine->getPluginManager().createBuiltInType<SqKilnPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltagePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltagePowerPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageTapePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageConsolePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageClipPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageCompPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageOptoPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageMuPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageBrigadePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageSpringPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltagePlatePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageBridgePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageOverdrivePlugin>();
        engine->getPluginManager().createBuiltInType<SqVoltageCapturePlugin>();
        engine->getPluginManager().createBuiltInType<SqSpindleDelayPlugin>();
        engine->getPluginManager().createBuiltInType<SqFissureFilterPlugin>();
        engine->getPluginManager().createBuiltInType<SqDuetFilterPlugin>();
        engine->getPluginManager().createBuiltInType<SqSpeckFilterPlugin>();
        engine->getPluginManager().createBuiltInType<SqMotePlugin>();
        engine->getPluginManager().createBuiltInType<SqMirrorwingPlugin>();
        engine->getPluginManager().createBuiltInType<SqTremorPlugin>();
        engine->getPluginManager().createBuiltInType<SqOrbitPanPlugin>();
        engine->getPluginManager().createBuiltInType<SqMirrorShiftPlugin>();
        engine->getPluginManager().createBuiltInType<SqMirrorShiftLitePlugin>();
        engine->getPluginManager().createBuiltInType<SqShutterPlugin>();
        engine->getPluginManager().createBuiltInType<SqShutterLitePlugin>();
        engine->getPluginManager().createBuiltInType<SqShardPlugin>();
        engine->getPluginManager().createBuiltInType<SqMurmurationPlugin>();
        engine->getPluginManager().createBuiltInType<SqMasqueradePlugin>();
        engine->getPluginManager().createBuiltInType<SqLarvaFilter2Plugin>();
        engine->getPluginManager().createBuiltInType<SqTwelvePhase2Plugin>();
        engine->getPluginManager().createBuiltInType<SqHiveRackPlugin>();
        engine->getPluginManager().createBuiltInType<SqSirenVerbPlugin>();
        engine->getPluginManager().createBuiltInType<SqMicClosetPlugin>();
        engine->getPluginManager().createBuiltInType<SqLarynxPlugin>();
        engine->getPluginManager().createBuiltInType<SqExhalePlugin>();
        engine->getPluginManager().createBuiltInType<SqHiveChoirPlugin>();
        engine->getPluginManager().createBuiltInType<SqDoubleWing2Plugin>();
        engine->getPluginManager().createBuiltInType<SqMutantPlugin>();
        engine->getPluginManager().createBuiltInType<SqVoxMothPlugin>();
        engine->getPluginManager().createBuiltInType<SqTalkWingPlugin>();
        engine->getPluginManager().createBuiltInType<SqCleanRoomPlugin>();
        engine->getPluginManager().createBuiltInType<SqSirenwingPlugin>();
        engine->getPluginManager().createBuiltInType<SqMothKeyPlugin>();
        engine->getPluginManager().createBuiltInType<SqSirenCompPlugin>();
        engine->getPluginManager().createBuiltInType<SqSirenEqPlugin>();
        engine->getPluginManager().createBuiltInType<SqHushDeEss2Plugin>();
        engine->getPluginManager().createBuiltInType<SqRingPlugin>();
        engine->getPluginManager().createBuiltInType<SqPhase12Plugin>();
        engine->getPluginManager().createBuiltInType<SqBucketPlugin>();
        te::setDefaultPanLaw ((te::PanLaw) Prefs::getInt ("mx_panLaw", (int) te::PanLaw3dBCenter));

        session = std::make_unique<Session> (*engine);
        Skins::presetsRoot() = session->sessionsDir.getChildFile ("Plugin Presets");
        session->canSaveAndBounce = [this] { return licence->canSaveAndBounce(); };
        session->pickColour = [] (int index, const juce::String& kind)
        {
            // audio tracks walk the palette; instruments / busses take fixed accents so track types read at a glance
            if (kind == "instrument") return Theme::violet();
            if (kind == "bus") return Theme::mint();
            return Theme::nextTrackColour (index);
        };
        uiRaw->getEdit = [this] { return session->edit.get(); };
        uiRaw->onMessage = [this] (const juce::String& m) { session->log.add ("Engine", m); };
        session->onEditOpened = [this] (const juce::File& f)
        {
            props->setValue ("lastSession", f.getFullPathName());
            props->saveIfNeeded();
        };

        scanner = std::make_unique<PluginScanner> (*engine);
        if (scanner->getRestoredFromBackup() > 0) session->log.add ("Squelchmoth", "Restored " + juce::String (scanner->getRestoredFromBackup()) + " plug-in(s) from the plug-in list backup");
        tools = std::make_unique<McpTools> (*session, *scanner);
        server = std::make_unique<McpServer> (*tools, *props);
        tunnel = std::make_unique<Tunnel>();

        // Open the last session, or a file passed on the command line, or make a new one.
        juce::File toOpen (commandLine.unquoted().trim());
        if (! toOpen.existsAsFile())
            toOpen = juce::File (props->getValue ("lastSession"));
        LoadNote::enabled() = true;       // 2.70.9: from here on (the session opened at start-up included) a loading third-party plug-in is named on screen
        if (! (toOpen.existsAsFile() && session->openSession (toOpen)))
            session->newSession ("My First Session");

        if (server->start())
            session->log.add ("Squelchmoth", "Claude control server listening on " + server->getLocalUrl().upToLastOccurrenceOf ("/mcp/", false, false));
        else
            session->log.add ("Squelchmoth", "Could not start the Claude control server: " + server->getLastError(), false);

        if (Prefs::claudeAutoConnect())
            tunnel->startTunnel (server->getPort());

        mainWindow = std::make_unique<MainWindow> (*session, *tools, *server, *tunnel, *scanner, *props, *licence);
       #if JUCE_MAC
        offerToInstallIfRunFromElsewhere();
       #endif
        if (auto why = CrashGuard::explanation(); why.isNotEmpty())
        {
            session->log.add ("Squelchmoth", why.upToFirstOccurrenceOf ("\n", false, false), false);
            juce::Timer::callAfterDelay (1200, [why] { Ui::message (juce::MessageBoxIconType::WarningIcon,
                                                                    CrashGuard::state().crashedLastTime ? "Squelchmoth recovered" : "Safe Mode", why); });
        }
        session->log.add ("Squelchmoth", licence->statusText());
        if (licence->isDemo())
            session->log.add ("Squelchmoth", "Demo edition: the basics, free forever. Help > Licences and Upgrades unlocks the full program and the add-on packs.");
        // Auto-Save + Auto Backup (never while playing or recording) and, after a crash, an offer of the newest backup
        autoSaver = std::make_unique<AutoSaver> (*session);
        // 1.91: the Safety Net - it needs to know where the backups are, and how to shout
        Guard::net().backupsNewestFirst = [this]
        {
            juce::StringArray out;
            if (session != nullptr) for (auto& b : AutoSaver::listBackups (session->getFile())) out.add (b.file.getFullPathName());
            return out;
        };
        Guard::net().tracksInBackup = [] (const juce::String& path) { return AutoSaver::tracksInFile (juce::File (path)); };
        Guard::net().onLoss = []
        {
            const auto loss = Guard::net().lastLoss();
            Ui::message (juce::MessageBoxIconType::WarningIcon, "Work went missing",
                "Squelchmoth noticed this session go from " + juce::String (loss.before) + " tracks to " + juce::String (loss.after)
                + ", and nothing had asked for that.\n\nAutomatic saving is switched off until you say otherwise, so nothing has been written over. "
                  "Try Undo first.\n\n"
                + (loss.rescueFile.isNotEmpty() ? "If Undo does not bring it back, the newest backup that still holds the work is:\n"
                                                  + juce::File (loss.rescueFile).getFileName() + "\n(File > Restore from Backup..., or ask Claude for crash_recovery action rescue)."
                                                : "No backup holding the work was found. Do not save; copy the session file somewhere safe first."));
        };
        if (CrashGuard::state().crashedLastTime)
            juce::Timer::callAfterDelay (2500, [this] { if (session != nullptr) AutoSaver::offerRecovery (*session); });

        // Plugins are found automatically: every launch scans for anything new (only new files are opened).
        if (Prefs::getBool ("pl_scanAtLaunch", true) || ! props->getBoolValue ("didFirstScan", false))
        {
            bool first = ! props->getBoolValue ("didFirstScan", false);
            props->setValue ("didFirstScan", true);
            props->saveIfNeeded();
            juce::Timer::callAfterDelay (1500, [this, first]
            {
                scanner->startScan (false);
                session->log.add ("Squelchmoth", first ? "First launch: finding your VST3 / Audio Unit plugins in the background (Setup > Plugins shows progress)."
                                                       : "Checking for new plugins in the background.");
            });
        }
    }

    void shutdown() override
    {
        HangWatch::end();
        if (session != nullptr && props != nullptr)
        {
            props->setValue ("lastSession", session->getFile().getFullPathName());
            props->saveIfNeeded();
        }
        LoadNote::end();
        mainWindow.reset();
        autoSaver.reset();
        tunnel.reset();
        server.reset();
        tools.reset();
        scanner.reset();
        session.reset();
        engine.reset();
        CrashGuard::end();
        if (MemoryWatch::restartWanted()) MemoryWatch::startAgain();      // 2.70.5: the memory watch was switched on or off - come back up by itself
    }

    /** 1.32: quitting always asks about the open session first: Save, Don't Save or Cancel. (Before, it saved without asking.) */
    void systemRequestedQuit() override
    {
        if (session == nullptr || session->edit == nullptr || mainWindow == nullptr || ! session->savingAllowed()) { quit(); return; }
        if (quitQuestionShowing) return;
        quitQuestionShowing = true;
        const bool changed = session->edit->hasChangedSinceSaved();
        const auto name = session->getFile().getFileNameWithoutExtension();
        juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, "Quit Squelchmoth",
            "Save \"" + name + "\" before quitting?" + (changed ? "\n\nIt has changes that are not saved yet." : "\n\nNothing has changed since it was last saved."),
            "Save", "Don't Save", "Cancel", mainWindow.get(),
            juce::ModalCallbackFunction::create ([this] (int result)
            {
                quitQuestionShowing = false;
                if (result == 0 || session == nullptr) return;                       // Cancel: keep working
                if (result == 1)
                {
                    if (! session->save())
                    {
                        Ui::message (juce::MessageBoxIconType::WarningIcon, "Couldn't save", "The session could not be saved, so Squelchmoth has not quit. Try File > Save As to another place.");
                        return;
                    }
                }
                else session->saveOnClose = false;                                    // Don't Save: leave the file as it was last saved
                quit();
            }));
    }
    bool quitQuestionShowing = false;

    void timerCallback() override {}

    void anotherInstanceStarted (const juce::String& cl) override
    {
        juce::File f (cl.unquoted().trim());
        if (f.existsAsFile() && session) session->openSession (f);
    }

    class MainWindow : public juce::DocumentWindow, private juce::Timer
    {
    public:
        MainWindow (Session& s, McpTools& t, McpServer& srv, Tunnel& tun, PluginScanner& sc, juce::PropertiesFile& p, Licence& lic)
            : DocumentWindow ("Squelchmoth - " + s.getFile().getFileNameWithoutExtension(), Theme::bg(), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            sqmMainWindow() = this;   // secondary windows attach to this one (one taskbar icon)
            setContentOwned (new MainComponent (s, t, srv, tun, sc, p, lic), true);
            setResizable (true, false);
            setResizeLimits (1000, 640, 10000, 10000);
            SqScreen::centre (*this, getWidth(), getHeight());
            setVisible (true);
            getContentComponent()->grabKeyboardFocus();
           #if JUCE_WINDOWS
            startTimerHz (4);   // any new editor / dialog window joins the main window's single taskbar icon
           #endif
        }

        ~MainWindow() override              { stopTimer(); sqmDetachAll(); if (sqmMainWindow() == this) sqmMainWindow() = nullptr; }
        void timerCallback() override       { sqmAttachAll(); }
        void closeButtonPressed() override  { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

private:
    std::unique_ptr<juce::PropertiesFile> props;
    std::unique_ptr<Licence> licence;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<Session> session;
    std::unique_ptr<PluginScanner> scanner;
    std::unique_ptr<McpTools> tools;
    std::unique_ptr<McpServer> server;
    std::unique_ptr<Tunnel> tunnel;
    std::unique_ptr<AutoSaver> autoSaver;
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (SquelchmothApp)
