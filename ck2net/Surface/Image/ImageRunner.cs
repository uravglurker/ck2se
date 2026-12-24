using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The full pass: every entity of the five registries the manifest names, against every row the table carries for its kind.</summary>
internal sealed partial class ImageRunner
{
    internal const string KindCharacter = "character";
    internal const string KindProvince = "province";
    internal const string KindTitle = "title";
    internal const string KindReligion = "religion";
    internal const string KindCulture = "culture";

    private static readonly (string Kind, string Base, char Code)[] Kinds =
    {
        (KindCharacter, "Character", 'c'),
        (KindProvince, "Province", 'p'),
        (KindTitle, "Title", 't'),
        (KindReligion, "ReligionInstance", 'r'),
        (KindCulture, "CultureInstance", 'u'),
    };

    internal const int TitleSlotsPerBlock = 0x400;
    internal const int TitleSlotStride = 0xd38;
    internal const int TitleEntryStride = 0x10;
    internal const int TitleEntrySlot = 0x08;
    internal const int TitleSlotMarker = 0x18;
    internal const uint TitleMarkerFree = 0xffffffff;
    internal const uint TitleIdMask = 0xffffff;

    private const int ReligionIdOffset = 0x100;
    private const int CultureGroupHeadOffset = 0x10;
    private const int CultureNodeNextOffset = 0x10;

    // The census's cap, so a corrupt linked list cannot walk forever.
    private const int CapCulture = 4096;

    private const int CapDefinitions = 100_000;

    private readonly ImageHost _host;
    private readonly ImageFile _image;
    private readonly ImageManifest _manifest;
}
