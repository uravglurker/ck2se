// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-base-types
// Manifest sha256 and row counts: ck2net/Host/native/gen/ck2net_provenance.g.h

#include "ck2net_base_table.g.h"

// The table is constexpr; this translation unit exists so a normal build compiles the
// generated header and checks the counts against each other, not against a literal.
namespace ck2net
{
    static_assert(sizeof(kBaseRows) / sizeof(kBaseRows[0]) == kBaseMemberCount,
                  "the row array length drifted from kBaseMemberCount");
    static_assert(kBaseManifestMemberCount >= kBaseMemberCount,
                  "the manifest has fewer attributed members than native rows");
}
