// Squelchmoth 1.96 - the `atlas` tool: the style records the Beat Architect plays from (super-prompt 2.1).
// Included inside the McpTools class body.

void registerAtlasTools()
{
    add ("atlas",
         "The Atlas: Squelchmoth's style records - how a style is built, measured and written down (tempo, feel, swing, "
         "drum grammar, 808 behaviour, harmony, palette, arrangement, loudness), so a plain request builds the right beat.\n"
         " action find (default): words in, the record that plays them out ('dark uk drill', 'jazzy pluggnb', 'jerk', "
         "'sleepy lofi'). This is the same resolver build_beat uses, so you can check what a request will build before building it.\n"
         " action get: one record by its id (atlas action list for the ids). action list: every record, by family. "
         "action count: how many records there are and how many were written from sources read for them. "
         "json true: the record as data instead of words.\n"
         "A record is nameless by design: no artist, producer or product name is stored in the program. When the owner names "
         "someone, look that name up with web_search, read what is documented about the sound, then pick the record nearest it "
         "and change by hand what the record gets wrong - that is the intended way to answer 'make me a beat like <name>'. "
         "Each record says where its figures came from, and where the sources it was written from disagreed.",
         R"json({"type":"object","properties":{"action":{"type":"string","enum":["find","get","list","count"]},"text":{"type":"string"},"id":{"type":"string"},"family":{"type":"string"},"json":{"type":"boolean"}}})json",
         [this] (const juce::var& a) -> ToolResult
         {
             juce::ignoreUnused (this);
             const auto action = str (a, "action", "find").toLowerCase();
             const bool wantJson = flag (a, "json");

             if (action == "count") return ToolResult::ok (Atlas::count() + ". The roster of names the traits were learnt "
                                                           "from is internal and does not ship; names the owner types are "
                                                           "resolved live from the web.");
             if (action == "list")
             {
                 const auto family = str (a, "family").toLowerCase();
                 if (wantJson)
                 {
                     juce::Array<juce::var> rows;
                     for (auto& r : Atlas::records()) if (family.isEmpty() || r.family.toLowerCase() == family) rows.add (Atlas::json (r));
                     if (rows.isEmpty()) return ToolResult::error ("No records in family \"" + str (a, "family") + "\"");
                     return ToolResult::ok (juce::JSON::toString (juce::var (rows)));
                 }
                 juce::String out; juce::String lastFamily; int shown = 0;
                 for (auto& r : Atlas::records())
                 {
                     if (! family.isEmpty() && r.family.toLowerCase() != family) continue;
                     if (r.family != lastFamily) { out << (shown > 0 ? "\n" : "") << r.family.toUpperCase() << "\n"; lastFamily = r.family; }
                     out << "  " << r.id.paddedRight (' ', 16) << juce::String (r.card.bpmLo) << "-" << juce::String (r.card.bpmHi) << " BPM"
                         << (r.card.halfTime ? ", half-time" : "") << ", " << r.card.kit
                         << (r.researched ? "" : "  (earlier style card)") << "\n";
                     ++shown;
                 }
                 if (shown == 0) return ToolResult::error ("No records in family \"" + str (a, "family") + "\". atlas action list shows every family.");
                 return ToolResult::ok (out + "\n" + Atlas::count() + ". atlas action get id <id> for one record's figures.");
             }
             if (action == "get")
             {
                 const auto id = str (a, "id");
                 if (id.isEmpty()) return ToolResult::error ("get needs an id (atlas action list for the ids)");
                 auto* r = Atlas::byId (id);
                 if (r == nullptr) return ToolResult::error ("No record \"" + id + "\". atlas action list shows the ids, or "
                                                             "atlas action find text \"" + id + "\" to resolve it as words.");
                 return ToolResult::ok (wantJson ? juce::JSON::toString (Atlas::json (*r)) : Atlas::describe (*r));
             }
             // find
             const auto text = str (a, "text", str (a, "id"));
             if (text.isEmpty()) return ToolResult::error ("find needs text (\"dark uk drill\", \"jazzy pluggnb\", \"jerk\"...)");
             auto* r = Atlas::find (text);
             if (r == nullptr) return ToolResult::error ("The Atlas is empty");
             return ToolResult::ok (wantJson ? juce::JSON::toString (Atlas::json (*r))
                                             : "\"" + text + "\" builds from:\n" + Atlas::describe (*r)
                                               + "\nbuild_beat style \"" + text + "\" plays exactly this record.");
         });
}
