#pragma once
// Squelchmoth - the Claude panel: a guided connection wizard with live status lights, the public link,
// one-click copy, provider fallback, a self-test, a diagnostics export and the live log of what
// Claude does inside the DAW.

#include "McpServer.h"
#include "Tunnel.h"
#include "LocalLink.h"
#include "Theme.h"

class ClaudePanel : public juce::Component,
                    private juce::ChangeListener,
                    private juce::Timer
{
public:
    static constexpr const char* connectorsPage = "https://claude.ai/settings/connectors";

    ClaudePanel (Session& s, McpServer& srv, Tunnel& t, juce::PropertiesFile& p)
        : session (s), server (srv), tunnel (t), props (p)
    {
        heading.setText ("Let Claude or ChatGPT drive Squelchmoth", juce::dontSendNotification);
        heading.setFont (Theme::font (24.0f, true));
        heading.setColour (juce::Label::textColourId, Theme::acid());
        addAndMakeVisible (heading);

        sub.setText ("Claude (claude.ai) or ChatGPT (chatgpt.com) controls every track, clip, plugin and transport function through a private link only this computer answers.", juce::dontSendNotification);
        sub.setFont (Theme::font (13.0f));
        sub.setColour (juce::Label::textColourId, Theme::dim());
        addAndMakeVisible (sub);

        for (int i = 0; i < 5; ++i)
        {
            addAndMakeVisible (stepLabels[i]);
            stepLabels[i].setFont (Theme::font (14.0f));
        }

        steps.setMultiLine (true);
        steps.setReadOnly (true);
        steps.setFont (Theme::font (14.0f));
        steps.setColour (juce::TextEditor::backgroundColourId, Theme::panel());
        steps.setColour (juce::TextEditor::outlineColourId, Theme::line());
        steps.setText (
            "THREE WAYS TO LET CLAUDE RUN SQUELCHMOTH. Pick one. A and B use your normal Claude sign-in:\n"
            "no API key and no Claude Console.\n\n"
            "A. THE CLAUDE DESKTOP APP, DIRECT  (set up once, for good - nothing to paste, nothing that changes)\n"
            "1. Press  ADD TO CLAUDE DESKTOP APP.\n"
            "2. Quit the Claude desktop app completely and open it again (one time).\n"
            "3. Ask Claude: \"Use Squelchmoth: what is in my session?\"\n"
            "    Claude talks to Squelchmoth straight on this computer: no public link, no account, no internet link needed.\n"
            "    When Squelchmoth is closed, Claude can open it. (No Claude desktop app yet? It is free at claude.ai/download.)\n\n"
            "B. CLAUDE.AI IN A BROWSER OR ON A PHONE  (set up once with a permanent address)\n"
            "1. Press  MAKE THE LINK PERMANENT  and follow its three steps (a free ngrok account). The address then stays\n"
            "    the same every time Squelchmoth opens, so the connector is added to claude.ai once and never again.\n"
            "2. Press  CONNECT CLAUDE  and wait for the lights above to turn green, then press  COPY LINK.\n"
            "3. Press  OPEN CLAUDE CONNECTORS  (claude.ai > Settings > Connectors), click  Add custom connector.\n"
            "    Name: Squelchmoth.  Paste the link in the URL field. No sign-in / OAuth. Click Add.\n"
            "4. In a chat, click the  +  (or tools) button, open Connectors, switch Squelchmoth on and ask:\n"
            "    \"Use Squelchmoth: make a 92 BPM lo-fi beat with keys, bass and drums, then bounce it.\"\n"
            "Keep Squelchmoth open while Claude works. Without step 1 the link still works, but its address changes each\n"
            "time you connect and the connector has to be given the new one. The free ngrok plan carries 20,000 requests\n"
            "and 1 GB a month, which is plenty for one studio. Custom connectors need a Claude Pro, Max, Team or\n"
            "Enterprise plan. Old connectors on claude.ai that point at earlier addresses can be deleted.\n\n"
            "C. SQUELCHMOTH CHAT, INSIDE THIS APP  (optional - the only way that uses an API key)\n"
            "The chat panel has a CLAUDE / CHATGPT switch: same tools, with your own API key from the Claude Console\n"
            "or from OpenAI. Use it if you would rather pay per use than use your Claude plan.\n\n"
            "CHATGPT INSTEAD OF CLAUDE.AI (same link as B, same full control)\n"
            "1. Do steps 1 and 2 of B (permanent link, connect, copy the link).\n"
            "2. Press  OPEN CHATGPT GUIDE  - OpenAI's page on adding your own MCP server to ChatGPT (it needs Developer mode,\n"
            "    on a paid ChatGPT plan, on the web).\n"
            "3. Following that page, turn Developer mode on and create a new app / connector: Name: Squelchmoth, MCP server URL: the\n"
            "    link you copied, authentication: none. Save it.\n"
            "4. In a new ChatGPT chat, open the  +  menu, choose Developer mode and select Squelchmoth, then ask what you want.\n"
            "    ChatGPT asks you to approve actions that change the session before it runs them.");
        addAndMakeVisible (steps);

        connectBtn.setColour (juce::TextButton::buttonColourId, Theme::violet());
        connectBtn.onClick = [this] { tunnel.isActive() ? tunnel.stopTunnel() : tunnel.startTunnel (server.getPort()); update(); };
        addAndMakeVisible (connectBtn);

        copyBtn.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (getConnectorUrl()); copyBtn.setButtonText ("COPIED"); juce::Timer::callAfterDelay (1500, [sp = juce::Component::SafePointer<juce::TextButton> (&copyBtn)] { if (sp) sp->setButtonText ("COPY LINK"); }); };
        addAndMakeVisible (copyBtn);

        openBtn.onClick = [] { juce::URL (connectorsPage).launchInDefaultBrowser(); };
        addAndMakeVisible (openBtn);

        testBtn.onClick = [this] { runSelfTest(); };
        addAndMakeVisible (testBtn);

        diagBtn.onClick = [this]
        {
            juce::SystemClipboard::copyTextToClipboard (diagnosticsText());
            diagBtn.setButtonText ("COPIED - paste to Claude");
            juce::Timer::callAfterDelay (2500, [sp = juce::Component::SafePointer<juce::TextButton> (&diagBtn)] { if (sp) sp->setButtonText ("COPY DIAGNOSTICS"); });
        };
        addAndMakeVisible (diagBtn);

        gptBtn.setTooltip ("help.openai.com: connecting your own MCP server in ChatGPT (Developer mode)");
        gptBtn.onClick = [] { juce::URL ("https://help.openai.com/en/articles/12584461-developer-mode-and-mcp-apps-in-chatgpt").launchInDefaultBrowser(); };
        addAndMakeVisible (gptBtn);

        provider.addItem ("Cloudflare quick tunnel (no account, address changes)", 1);
        provider.addItem ("ngrok (free account, PERMANENT address, strict networks)", 2);
        provider.addItem ("Pinggy via SSH on port 443 (no account, 60 min)", 3);
        auto prov = Prefs::tunnelProvider();
        provider.setSelectedId (prov == "ngrok" ? 2 : prov == "pinggy" ? 3 : 1, juce::dontSendNotification);
        provider.onChange = [this]
        {
            const char* keys[] = { "cloudflare", "ngrok", "pinggy" };
            Prefs::set ("cl_provider", keys[juce::jlimit (0, 2, provider.getSelectedId() - 1)]);
            if (provider.getSelectedId() == 2 && Prefs::ngrokToken().isEmpty()) { askNgrokToken(); return; }   // the dialog switches over once it has the token
            if (tunnel.isActive()) { tunnel.stopTunnel(); tunnel.startTunnel (server.getPort()); }
            update();
        };
        addAndMakeVisible (provider);

        desktopBtn.setTooltip ("Registers Squelchmoth in the Claude desktop app on this computer, once. Claude then reaches Squelchmoth directly: no public link, no account, no API key.");
        desktopBtn.onClick = [this]
        {
            if (LocalLink::registered())
            {
                for (auto& d : LocalLink::claudeFolders()) LocalLink::removeFrom (d.getChildFile ("claude_desktop_config.json"));
                session.log.add ("Squelchmoth", "Removed from the Claude desktop app. Quit and reopen the Claude desktop app to finish.");
                Ui::message (juce::MessageBoxIconType::InfoIcon, "Claude desktop app", "Squelchmoth was taken out of the Claude desktop app's settings.\n\nQuit the Claude desktop app completely and open it again to finish.");
            }
            else
            {
                LocalLink::writeLinkFile (server.getLocalUrl());
                bool ok = false;
                auto words = LocalLink::registerWithClaudeDesktop (ok);
                session.log.add ("Squelchmoth", ok ? "Added to the Claude desktop app (direct, permanent). Quit and reopen the Claude desktop app once." : words.replace ("\n", " "), ok);
                Ui::message (ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon, "Claude desktop app", words);
                if (! ok && ! LocalLink::claudeDesktopInstalled()) juce::URL ("https://claude.ai/download").launchInDefaultBrowser();
            }
            slowTick = 0;
            update();
        };
        addAndMakeVisible (desktopBtn);

        permanentBtn.setTooltip ("Gives the link for claude.ai an address that never changes, so the connector is added once and never again (a free ngrok account).");
        permanentBtn.onClick = [this] { askNgrokToken(); };
        addAndMakeVisible (permanentBtn);

        linkKind.setFont (Theme::font (12.5f, true));
        addAndMakeVisible (linkKind);

        providerLabel.setText ("Link provider:", juce::dontSendNotification);
        providerLabel.setFont (Theme::font (12.0f));
        providerLabel.setColour (juce::Label::textColourId, Theme::dim());
        addAndMakeVisible (providerLabel);

        newSecretBtn.onClick = [this]
        {
            server.regenerateToken();
            server.stop();
            server.start();
            LocalLink::writeLinkFile (server.getLocalUrl());
            session.log.add ("Squelchmoth", "New secret created. Old Claude links no longer work; copy the new one.");
            update();
        };
        addAndMakeVisible (newSecretBtn);

        autoConnect.setToggleState (Prefs::claudeAutoConnect(), juce::dontSendNotification);
        autoConnect.onClick = [this] { Prefs::set ("cl_autoConnect", autoConnect.getToggleState()); };
        addAndMakeVisible (autoConnect);

        urlBox.setReadOnly (true);
        urlBox.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold)));
        urlBox.setColour (juce::TextEditor::textColourId, Theme::mint());
        addAndMakeVisible (urlBox);

        localUrl.setReadOnly (true);
        localUrl.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain)));
        addAndMakeVisible (localUrl);
        localLabel.setText ("This computer's own address (what the Claude desktop app uses through the direct line; also works in Claude Code):", juce::dontSendNotification);
        localLabel.setColour (juce::Label::textColourId, Theme::dim());
        localLabel.setFont (Theme::font (11.5f));
        addAndMakeVisible (localLabel);

        logTitle.setText ("WHAT CLAUDE / CHATGPT IS DOING", juce::dontSendNotification);
        logTitle.setFont (Theme::font (12.0f, true));
        logTitle.setColour (juce::Label::textColourId, Theme::dim());
        addAndMakeVisible (logTitle);

        log.setMultiLine (true);
        log.setReadOnly (true);
        log.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain)));
        log.setColour (juce::TextEditor::backgroundColourId, Theme::bg());
        addAndMakeVisible (log);

        // the direct line: keep the address file current, and follow the app if it was moved since it was registered
        LocalLink::writeLinkFile (server.getLocalUrl());
        LocalLink::refreshIfMoved();

        tunnel.addChangeListener (this);
        session.log.addChangeListener (this);
        update();
        refreshLog();
        startTimerHz (2);
    }

    ~ClaudePanel() override
    {
        tunnel.removeChangeListener (this);
        session.log.removeChangeListener (this);
    }

    juce::String getConnectorUrl() const
    {
        auto base = tunnel.getPublicBase();
        return base.isNotEmpty() ? base + server.getPath() : juce::String();
    }

    std::function<void (const juce::String&, bool)> onStatus;

    /** Checks the whole chain: local server answers MCP initialize, link registered, public /health reachable. */
    void runSelfTest()
    {
        juce::String report;
        // 1. local protocol round trip
        juce::String sid; bool notif = false;
        auto reply = server.handleBody (R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"selftest","version":"1"}}})", sid, notif);
        bool initOk = reply.contains ("squelchmoth") && reply.contains ("protocolVersion");
        auto list = server.handleBody (R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})", sid, notif);
        auto nTools = juce::JSON::parse (list)["result"]["tools"].size();
        report << (initOk ? "PASS" : "FAIL") << "  MCP protocol: initialize answered, " << nTools << " tools listed\n";
        report << (server.isRunning() ? "PASS" : "FAIL") << "  Control server listening on 127.0.0.1:" << server.getPort() << "\n";
        auto bundled = Tunnel::bundledCloudflared();
        report << (bundled.existsAsFile() ? "PASS" : "INFO") << "  Link tool: " << (bundled.existsAsFile() ? "cloudflared bundled inside the app" : "cloudflared not bundled - will download on first connect") << "\n";
        auto stage = tunnel.getStage();
        report << (stage == Tunnel::Stage::reachable ? "PASS" : stage == Tunnel::Stage::registered ? "WARN" : "FAIL") << "  Public link: " << tunnel.getState() << "\n";
        if (stage == Tunnel::Stage::registered || stage == Tunnel::Stage::reachable) tunnel.requestReachabilityTest();
        report << (server.getRequestCount() > 0 ? "PASS" : "INFO") << "  claude.ai has " << (server.getRequestCount() > 0 ? "already called in (" + juce::String (server.getRequestCount()) + " requests)" : "not called in yet - add the connector on claude.ai") << "\n";
        if (stage == Tunnel::Stage::failed || stage == Tunnel::Stage::off)
            report << "\nNEXT STEP: press CONNECT CLAUDE. If it fails on this network, choose ngrok in the provider menu (free account) - it uses the normal web port.";
        else if (stage == Tunnel::Stage::reachable)
            report << "\nEverything on this Mac is working. If claude.ai still says it cannot connect, make sure you pasted the full link (ending in the long secret) and chose no authentication.";
        session.log.add ("Self-test", report.replace ("\n", "  |  "), ! report.contains ("FAIL"));
        Ui::message (report.contains ("FAIL") ? juce::MessageBoxIconType::WarningIcon : juce::MessageBoxIconType::InfoIcon, "Claude connection self-test", report);
    }

    juce::String diagnosticsText() const
    {
        juce::String s;
        s << "Squelchmoth " << JUCE_APPLICATION_VERSION_STRING << " diagnostics  " << juce::Time::getCurrentTime().toString (true, true) << "\n";
        s << "OS: " << juce::SystemStats::getOperatingSystemName() << "  CPU: " << juce::SystemStats::getCpuModel() << "\n";
        s << "Server running: " << (server.isRunning() ? "yes" : "no") << "  port " << server.getPort() << "  requests " << server.getRequestCount() << "  last error: " << server.getLastError() << "\n";
        s << "Provider: " << Prefs::tunnelProvider() << "  stage: " << (int) tunnel.getStage() << "  state: " << tunnel.getState() << "\n";
        s << "Public base: " << tunnel.getPublicBase() << "\n";
        s << "Bundled cloudflared: " << (Tunnel::bundledCloudflared().existsAsFile() ? "yes" : "no") << "\n\n--- link log ---\n" << tunnel.getDiagnostics() << "\n\n--- activity ---\n";
        auto entries = session.log.getEntries();
        for (size_t i = entries.size() > 40 ? entries.size() - 40 : 0; i < entries.size(); ++i)
            s << entries[i].time.formatted ("%H:%M:%S") << " [" << entries[i].source << "] " << entries[i].text << "\n";
        return s;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::bg());
        // status lights
        for (int i = 0; i < 5; ++i)
        {
            auto r = stepLabels[i].getBounds();
            auto light = juce::Rectangle<float> ((float) r.getX() - 22, (float) r.getCentreY() - 7, 14, 14);
            g.setColour (lights[i] == 2 ? Theme::mint() : lights[i] == 1 ? Theme::amber() : Theme::line());
            g.fillEllipse (light);
            if (lights[i] == 2) { g.setColour (Theme::bg()); g.drawLine (light.getX() + 3, light.getCentreY(), light.getCentreX() - 1, light.getBottom() - 4, 2.0f); g.drawLine (light.getCentreX() - 1, light.getBottom() - 4, light.getRight() - 3, light.getY() + 3, 2.0f); }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 16);
        auto left = r.removeFromLeft (juce::jmin (820, r.getWidth() * 3 / 5));
        r.removeFromLeft (20);

        heading.setBounds (left.removeFromTop (34));
        sub.setBounds (left.removeFromTop (22));
        left.removeFromTop (8);
        for (int i = 0; i < 5; ++i) stepLabels[i].setBounds (left.removeFromTop (22).withTrimmedLeft (28));
        left.removeFromTop (10);

        auto row = left.removeFromTop (40);
        connectBtn.setBounds (row.removeFromLeft (200)); row.removeFromLeft (8);
        copyBtn.setBounds (row.removeFromLeft (120)); row.removeFromLeft (8);
        openBtn.setBounds (row.removeFromLeft (230)); row.removeFromLeft (8);
        testBtn.setBounds (row.removeFromLeft (110));
        left.removeFromTop (8);
        auto row2 = left.removeFromTop (30);
        desktopBtn.setBounds (row2.removeFromLeft (290)); row2.removeFromLeft (8);
        permanentBtn.setBounds (row2.removeFromLeft (270));
        left.removeFromTop (6);
        linkKind.setBounds (left.removeFromTop (20));
        left.removeFromTop (2);
        urlBox.setBounds (left.removeFromTop (32));
        left.removeFromTop (8);
        auto prow = left.removeFromTop (26);
        providerLabel.setBounds (prow.removeFromLeft (90));
        provider.setBounds (prow.removeFromLeft (360)); prow.removeFromLeft (10);
        autoConnect.setBounds (prow);
        left.removeFromTop (10);
        steps.setBounds (left.removeFromTop (juce::jmax (150, left.getHeight() - 120)));
        left.removeFromTop (8);
        localLabel.setBounds (left.removeFromTop (18));
        localUrl.setBounds (left.removeFromTop (24));
        left.removeFromTop (6);
        auto brow = left.removeFromTop (26);
        newSecretBtn.setBounds (brow.removeFromLeft (220)); brow.removeFromLeft (8);
        diagBtn.setBounds (brow.removeFromLeft (220)); brow.removeFromLeft (8);
        gptBtn.setBounds (brow.removeFromLeft (200));

        logTitle.setBounds (r.removeFromTop (22));
        log.setBounds (r);
    }

    void update()
    {
        if (slowTick++ % 6 == 0) desktopKnown = LocalLink::registered();      // a file read: every 3 seconds is plenty
        bool srv = server.isRunning();
        auto stage = tunnel.getStage();
        auto url = getConnectorUrl();
        bool bundled = Tunnel::bundledCloudflared().existsAsFile() || Tunnel::getToolsDir().getChildFile ("cloudflared").existsAsFile() || Prefs::tunnelProvider() != "cloudflare";

        lights[0] = srv ? 2 : 0;
        lights[1] = bundled ? 2 : (stage == Tunnel::Stage::preparing ? 1 : 0);
        lights[2] = url.isNotEmpty() ? 2 : (stage == Tunnel::Stage::starting || stage == Tunnel::Stage::preparing ? 1 : 0);
        lights[3] = stage == Tunnel::Stage::reachable ? 2 : (stage == Tunnel::Stage::registered || stage == Tunnel::Stage::linkCreated ? 1 : 0);
        lights[4] = server.getRequestCount() > 0 ? 2 : (stage == Tunnel::Stage::reachable ? 1 : 0);
        const bool carrying = url.isNotEmpty() && server.getRequestCount() > 0 && (stage == Tunnel::Stage::linkCreated || stage == Tunnel::Stage::registered);   // 1.84: requests are arriving, so stop saying "waiting"
        if (carrying) lights[3] = 2;

        stepLabels[0].setText (srv ? "Control server running on this Mac (port " + juce::String (server.getPort()) + ")" : "Control server NOT running: " + server.getLastError(), juce::dontSendNotification);
        stepLabels[1].setText (bundled ? "Link tool ready (" + juce::String (Prefs::tunnelProvider()) + ")" : "Link tool: downloading cloudflared on first connect", juce::dontSendNotification);
        stepLabels[2].setText (url.isNotEmpty() ? "Public link created" : (tunnel.isActive() ? "Creating the public link..." : "Public link: press CONNECT CLAUDE"), juce::dontSendNotification);
        stepLabels[3].setText (stage == Tunnel::Stage::reachable ? "Verified: the internet can reach Squelchmoth through the link"
                             : stage == Tunnel::Stage::registered && ! carrying ? "Link is up - verifying reachability..."
                             : carrying ? "The link is in use: requests are arriving"
                             : stage == Tunnel::Stage::linkCreated ? "Waiting for the link network to confirm..."
                             : stage == Tunnel::Stage::failed ? tunnel.getState() : "Reachability: not yet", juce::dontSendNotification);
        stepLabels[4].setText (server.getRequestCount() > 0 ? "claude.ai is talking to Squelchmoth (" + juce::String (server.getRequestCount()) + " requests)"
                             : "Add the connector on claude.ai (steps below) - this light turns green when Claude first calls in", juce::dontSendNotification);
        for (int i = 0; i < 5; ++i) stepLabels[i].setColour (juce::Label::textColourId, lights[i] == 2 ? Theme::text() : lights[i] == 1 ? Theme::amber() : (i == 3 && stage == Tunnel::Stage::failed ? Theme::red() : Theme::dim()));

        connectBtn.setButtonText (tunnel.isActive() ? "DISCONNECT" : "CONNECT CLAUDE");
        copyBtn.setEnabled (url.isNotEmpty());
        urlBox.setText (url.isNotEmpty() ? url : juce::String ("(press CONNECT CLAUDE - the link appears here)"), false);
        localUrl.setText (server.getLocalUrl(), false);

        const bool permanent = Tunnel::addressIsPermanent (Prefs::tunnelProvider(), Prefs::ngrokToken());
        permanentBtn.setButtonText (permanent ? "LINK IS PERMANENT (CHANGE TOKEN)" : "MAKE THE LINK PERMANENT");
        linkKind.setText (permanent ? (url.isNotEmpty() ? "Link for claude.ai: PERMANENT address. Add it to claude.ai once; it never changes."
                                                        : "Link for claude.ai: PERMANENT address. Press CONNECT CLAUDE to bring it up.")
                                    : "Link for claude.ai: TEMPORARY address (it changes each time you connect). Press MAKE THE LINK PERMANENT to fix it for good.", juce::dontSendNotification);
        linkKind.setColour (juce::Label::textColourId, permanent ? Theme::mint() : Theme::amber());
        desktopBtn.setButtonText (desktopKnown ? "IN THE CLAUDE DESKTOP APP (REMOVE)" : "ADD TO CLAUDE DESKTOP APP");

        auto st = tunnel.getState();
        if (onStatus) onStatus (stage == Tunnel::Stage::reachable ? "Claude link live" : st, stage == Tunnel::Stage::reachable || stage == Tunnel::Stage::registered);
        repaint();
    }

private:
    Session& session;
    McpServer& server;
    Tunnel& tunnel;
    juce::PropertiesFile& props;

    juce::Label heading, sub, localLabel, logTitle, providerLabel, stepLabels[5];
    int lights[5] = { 0, 0, 0, 0, 0 };
    juce::TextEditor steps, urlBox, localUrl, log;
    juce::TextButton connectBtn { "CONNECT CLAUDE" }, copyBtn { "COPY LINK" }, openBtn { "OPEN CLAUDE CONNECTORS" }, testBtn { "SELF-TEST" }, diagBtn { "COPY DIAGNOSTICS" }, gptBtn { "OPEN CHATGPT GUIDE" }, newSecretBtn { "New secret (revoke old links)" };
    juce::ComboBox provider;
    juce::TextButton desktopBtn { "ADD TO CLAUDE DESKTOP APP" }, permanentBtn { "MAKE THE LINK PERMANENT" };
    juce::Label linkKind;
    int slowTick = 0;
    bool desktopKnown = false;
    juce::ToggleButton autoConnect { "Connect automatically at launch" };
    size_t lastLogCount = 0;

    /** The three steps that give the claude.ai link an address that never changes. */
    void askNgrokToken()
    {
        const bool had = Prefs::ngrokToken().isNotEmpty();
        auto aw = std::make_shared<juce::AlertWindow> ("Make the link permanent",
            "The link for claude.ai gets one address that never changes, so the connector is added once and never again.\n\n"
            "1. Press  Open ngrok  and create a free account (no card needed).\n"
            "2. On its dashboard open  Your Authtoken  and press Copy.\n"
            "3. Paste it below and press  Make permanent.\n\n"
            "The token stays on this computer. Free plan: one permanent address, 20,000 requests and 1 GB a month."
            + juce::String (had ? "\n\nA token is already saved. Leave the box empty to keep it." : ""),
            juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("tok", "", "Authtoken");
        aw->addButton ("Make permanent", 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton ("Open ngrok", 2);
        aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ClaudePanel> safe (this);
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([aw, safe, had] (int r)
        {
            aw->setVisible (false);
            if (r == 2) { juce::URL ("https://dashboard.ngrok.com/get-started/your-authtoken").launchInDefaultBrowser(); if (safe != nullptr) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->askNgrokToken(); }); return; }
            if (r != 1 || safe == nullptr) { if (safe != nullptr) safe->syncProvider(); return; }
            auto tok = aw->getTextEditorContents ("tok").trim().removeCharacters (" \t\r\n\"'");
            if (tok.isEmpty() && ! had) { Ui::message (juce::MessageBoxIconType::WarningIcon, "Make the link permanent", "No token was pasted, so nothing changed. The link still works, with an address that changes each time."); safe->syncProvider(); return; }
            if (tok.isNotEmpty()) Prefs::set ("cl_ngrokToken", tok);
            Prefs::set ("cl_provider", "ngrok");
            Prefs::set ("cl_autoConnect", true);
            safe->autoConnect.setToggleState (true, juce::dontSendNotification);
            safe->syncProvider();
            safe->tunnel.stopTunnel();
            safe->tunnel.startTunnel (safe->server.getPort());
            safe->session.log.add ("Squelchmoth", "The link is being made permanent. When the lights turn green, press COPY LINK and add it to claude.ai one last time.");
            safe->update();
        }));
    }

    /** Puts the provider menu back in step with what is saved (a cancelled dialog leaves ngrok without a token). */
    void syncProvider()
    {
        auto prov = Prefs::tunnelProvider();
        if (prov == "ngrok" && Prefs::ngrokToken().isEmpty()) { Prefs::set ("cl_provider", "cloudflare"); prov = "cloudflare"; }
        provider.setSelectedId (prov == "ngrok" ? 2 : prov == "pinggy" ? 3 : 1, juce::dontSendNotification);
    }

    void changeListenerCallback (juce::ChangeBroadcaster* b) override
    {
        if (b == &tunnel) update();
        else refreshLog();
    }

    void refreshLog()
    {
        auto entries = session.log.getEntries();
        if (entries.size() == lastLogCount) return;
        lastLogCount = entries.size();
        juce::String text;
        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
            text << it->time.formatted ("%H:%M:%S") << "  " << (it->ok ? "" : "!! ") << "[" << it->source << "] " << it->text << "\n";
        log.setText (text, false);
    }

    void timerCallback() override   { update(); }
};
