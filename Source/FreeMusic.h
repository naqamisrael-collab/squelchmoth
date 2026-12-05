#pragma once
// Squelchmoth 1.94 - finding music that is free to use.
//
// The Reference Library can fetch any file a site offers directly, but the user still has to find one. This searches
// the Internet Archive, which holds over two million audio items that carry a licence, and hands back direct file
// addresses ready for `library action fetch`.
//
// READ this session (2026-12-04), and VERIFIED against the live endpoints:
//   - search:    https://archive.org/advancedsearch.php?q=...&fl[]=a,b,c&rows=N&page=1&output=json
//                answers { responseHeader, response { numFound, docs[] } }. The server honours only the FIRST fl[]
//                parameter, so the fields are sent as ONE comma-joined value (asking for five as five parameters
//                came back with identifier alone - found by trying it).
//   - metadata:  https://archive.org/metadata/<identifier> -> { files[] { name, format, size, length, title, track,
//                album, creator, source, bitrate } }. EVERY number there is a JSON string, including size and length,
//                and length is sometimes seconds ("354.21") and sometimes minutes and seconds ("11:18").
//   - download:  https://archive.org/download/<identifier>/<file name>, which redirects to a storage host.
//   - their robot guidance REQUIRES a descriptive User-Agent and says to honour 429 and Retry-After.
//
// NOT USED, and why: ccMixter's query API refuses robots, so it is not read. Openverse's documentation page is a stub
// with nothing on it, so its audio API is not implemented. Neither is guessed at.
//
// OURS: the query we build, how a licence address is put into plain words, which file of an item is chosen, and the
// rule that an item with no licence is never offered.

#include <JuceHeader.h>
#include "WebAccess.h"

namespace FreeMusic
{
    struct Item
    {
        juce::String identifier, title, creator, licenceUrl, licence, itemPage;
        juce::String fileName, downloadUrl, format;
        juce::int64 bytes = 0;
        double seconds = 0;
    };

    /** A licence address in words. Returns empty when the address does not describe a licence we can explain. */
    inline juce::String licenceInWords (const juce::String& url)
    {
        const auto u = url.toLowerCase();
        if (u.isEmpty()) return {};
        if (u.contains ("publicdomain/zero") || u.contains ("/cc0")) return "CC0 - public domain, no conditions";
        if (u.contains ("publicdomain/mark") || u.contains ("publicdomain")) return "Public domain";
        if (u.contains ("creativecommons.org/licenses/"))
        {
            const auto rest = u.fromFirstOccurrenceOf ("licenses/", false, false);
            const auto code = rest.upToFirstOccurrenceOf ("/", false, false).toUpperCase();
            juce::String s = "CC " + code;
            if (code.contains ("NC")) s << " - free to use, but NOT in anything you sell";
            else if (code.contains ("ND")) s << " - free to use, but NOT changed (so not sampled)";
            else s << " - free to use, with credit";
            if (code.contains ("SA")) s << "; anything you make from it must carry the same licence";
            return s;
        }
        if (u.contains ("archive.org/about/terms") || u.contains ("rights")) return {};
        return {};
    }

    /** True when the licence allows a sample inside music the user may sell. ND and NC do not. */
    inline bool allowsSellingAndSampling (const juce::String& licenceUrl)
    {
        const auto u = licenceUrl.toLowerCase();
        if (u.contains ("publicdomain") || u.contains ("/cc0")) return true;
        if (! u.contains ("creativecommons.org/licenses/")) return false;
        const auto code = u.fromFirstOccurrenceOf ("licenses/", false, false).upToFirstOccurrenceOf ("/", false, false);
        return ! code.contains ("nc") && ! code.contains ("nd");
    }

    /** Tests only: points every address at a made-up archive on this computer. */
    inline juce::String& testBase() { static juce::String b; return b; }
    inline juce::String archiveBase() { return testBase().isNotEmpty() ? testBase() : juce::String ("https://archive.org"); }

    /** The search address. words may be empty (then it asks for anything with a licence). */
    inline juce::String searchUrl (const juce::String& words, int rows, int page, bool sellableOnly)
    {
        juce::String q = "mediatype:(audio) AND licenseurl:[* TO *]";
        if (sellableOnly) q << " AND NOT licenseurl:(*nc* OR *nd*)";
        const auto w = words.trim();
        if (w.isNotEmpty()) q << " AND (" << w << ")";
        juce::String u = archiveBase() + "/advancedsearch.php?q=" + juce::URL::addEscapeChars (q, false);
        u << "&fl%5B%5D=" << juce::URL::addEscapeChars ("identifier,title,creator,licenseurl,year,item_size", false);
        u << "&rows=" << juce::jlimit (1, 100, rows) << "&page=" << juce::jmax (1, page) << "&output=json";
        return u;
    }

    /** "354.21" or "11:18" -> seconds. */
    inline double lengthSeconds (const juce::String& text)
    {
        const auto t = text.trim();
        if (t.isEmpty()) return 0;
        if (! t.containsChar (':')) return t.getDoubleValue();
        double total = 0;
        juce::StringArray parts; parts.addTokens (t, ":", "");
        for (auto& p : parts) total = total * 60.0 + p.getDoubleValue();
        return total;
    }

    /** Which file of an item to take: a whole-track sound file, the best quality under the size cap. */
    inline bool chooseFile (const juce::var& metadata, juce::int64 mostBytes, Item& out)
    {
        struct Pick { int rank = -1; juce::int64 bytes = 0; const juce::var* v = nullptr; };
        Pick best;
        auto rankOf = [] (const juce::String& fmt, const juce::String& name) -> int
        {
            const auto f = fmt.toLowerCase(), n = name.toLowerCase();
            if (n.endsWith (".flac") || f.contains ("flac")) return 5;
            if (n.endsWith (".wav") || f.contains ("wave")) return 4;
            if (n.endsWith (".mp3") || f.contains ("mp3")) return 3;
            if (n.endsWith (".ogg") || f.contains ("ogg")) return 2;
            if (n.endsWith (".m4a") || f.contains ("aac")) return 1;
            return -1;
        };
        if (auto files = metadata["files"].getArray())
            for (auto& f : *files)
            {
                const auto name = f["name"].toString();
                const auto fmt = f["format"].toString();
                const int rank = rankOf (fmt, name);
                if (rank < 0) continue;
                if (fmt.containsIgnoreCase ("peaks") || fmt.containsIgnoreCase ("spectrogram")) continue;
                const juce::int64 bytes = (juce::int64) f["size"].toString().getLargeIntValue();
                if (bytes <= 0 || bytes > mostBytes) continue;
                if (rank > best.rank || (rank == best.rank && bytes > best.bytes)) best = { rank, bytes, &f };
            }
        if (best.v == nullptr) return false;
        const auto& f = *best.v;
        out.fileName = f["name"].toString();
        out.format = f["format"].toString();
        out.bytes = best.bytes;
        out.seconds = lengthSeconds (f["length"].toString());
        if (out.title.isEmpty()) out.title = f["title"].toString();
        if (out.creator.isEmpty()) out.creator = f["creator"].toString();
        out.downloadUrl = archiveBase() + "/download/" + out.identifier + "/" + juce::URL::addEscapeChars (out.fileName, false);
        return true;
    }

    /** Reads one JSON answer from an address (our own HTTP, off the message thread). */
    inline bool getJson (const juce::String& url, juce::var& out, juce::String& err)
    {
        auto o = Web::open (url, 25000);
        if (o.in == nullptr) { err = o.error; return false; }
        if (o.status == 429) { err = "The Internet Archive is asking us to slow down (429). Wait a minute and try again."; return false; }
        juce::MemoryOutputStream mo; juce::HeapBlock<char> buf (1 << 16);
        while (! o.in->isExhausted() && mo.getDataSize() < (size_t) (8 * 1024 * 1024))
        { const int n = o.in->read (buf, 1 << 16); if (n <= 0) break; mo.write (buf, (size_t) n); }
        out = juce::JSON::parse (juce::String::createStringFromData (mo.getData(), (int) mo.getDataSize()));
        if (! out.isObject()) { err = "The answer from " + Web::hostOf (url) + " was not readable."; return false; }
        return true;
    }

    /** Searches, then reads each item's file list and picks one file. */
    inline std::vector<Item> search (const juce::String& words, int wanted, bool sellableOnly, juce::int64 mostBytes, juce::String& err, juce::int64& totalFound)
    {
        std::vector<Item> out;
        juce::var answer;
        if (! getJson (searchUrl (words, juce::jlimit (1, 100, wanted * 3), 1, sellableOnly), answer, err)) return out;
        totalFound = (juce::int64) (double) answer["response"]["numFound"];
        auto docs = answer["response"]["docs"].getArray();
        if (docs == nullptr) { err = "The search answered nothing."; return out; }
        for (auto& d : *docs)
        {
            if ((int) out.size() >= wanted) break;
            Item it;
            it.identifier = d["identifier"].toString();
            if (it.identifier.isEmpty()) continue;
            it.title = d["title"].toString();
            if (auto c = d["creator"].getArray()) { if (! c->isEmpty()) it.creator = (*c)[0].toString(); }
            else it.creator = d["creator"].toString();
            it.licenceUrl = d["licenseurl"].toString();
            if (auto l = d["licenseurl"].getArray()) { if (! l->isEmpty()) it.licenceUrl = (*l)[0].toString(); }
            it.licence = licenceInWords (it.licenceUrl);
            if (it.licence.isEmpty()) continue;                       // no licence we can explain: never offered
            if (sellableOnly && ! allowsSellingAndSampling (it.licenceUrl)) continue;
            it.itemPage = archiveBase() + "/details/" + it.identifier;
            juce::var meta; juce::String e2;
            if (! getJson (archiveBase() + "/metadata/" + it.identifier, meta, e2)) continue;
            if (! chooseFile (meta, mostBytes, it)) continue;
            out.push_back (it);
        }
        if (out.empty() && err.isEmpty()) err = "Nothing in that search had a licence and a file we could use.";
        return out;
    }

    inline juce::String describe (const Item& it, int number)
    {
        juce::String s;
        s << "  " << number << ". " << (it.title.isNotEmpty() ? it.title : it.identifier);
        if (it.creator.isNotEmpty()) s << "  -  " << it.creator;
        if (it.seconds > 0) s << "  (" << juce::String (juce::roundToInt (it.seconds / 60.0)) << ":" << juce::String (juce::roundToInt (std::fmod (it.seconds, 60.0))).paddedLeft ('0', 2) << ")";
        s << "\n     " << it.licence;
        s << "\n     " << it.downloadUrl;
        s << "\n     " << it.itemPage;
        return s;
    }
}
