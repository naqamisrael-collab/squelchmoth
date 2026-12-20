#pragma once
// 2.61: a way back for a plug-in whose saved state no longer names its own kind.
//
// Speck Filter kept its filter type (low-pass, high-pass...) in a state property called "type" - the same property
// the engine uses to know WHICH plug-in a saved state is. Choosing a filter type, or loading any Speck preset, wrote a
// number over it, and the next time the session was opened the engine could not make the plug-in: the Speck Filter was
// simply gone from the track. The property is "filterType" now; this hook lets the engine ask us about a state it
// cannot place, so sessions saved by 2.60 and earlier get their Speck Filters back.
namespace SqRescue
{
    inline std::function<te::Plugin::Ptr (te::PluginCreationInfo)>& hook()   { static std::function<te::Plugin::Ptr (te::PluginCreationInfo)> f; return f; }
}
