using System;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The pure geometry/layout helpers: value types, empty rules, formulas, rounding and clamping.</summary>
internal static class UiSelfTest
{
    private static int _failures;

    public static int Run()
    {
        Console.WriteLine("\n[ui: geometry and layout helpers]");
        _failures = 0;

        CheckValueTypes();
        CheckEnums();
        Check1920x1080();
        Check1280x720();
        CheckOddCentering();
        CheckOversizedAndNegativeMargins();
        CheckAllAnchorsUniform();
        CheckAllAnchorsInsets();
        CheckFractionAndPercent();
        CheckClamp();
        CheckEmptyClientArea();
        CheckInvariantSweep();

        return _failures;
    }

    private static void CheckValueTypes()
    {
        UiSize emptySize = UiSize.Empty;
        Check(emptySize.Width == 0 && emptySize.Height == 0 && emptySize.IsEmpty,
            "UiSize.Empty is (0, 0) and IsEmpty");
        UiSize size = new UiSize(1920, 1080);
        Check(size.Width == 1920 && size.Height == 1080 && !size.IsEmpty,
            "UiSize keeps width and height");
        Check(new UiSize(0, 10).IsEmpty && new UiSize(10, 0).IsEmpty &&
              new UiSize(-1, 10).IsEmpty && new UiSize(10, -1).IsEmpty,
            "UiSize.IsEmpty is true when either side is <= 0");

        UiInsets uniform = new UiInsets(7);
        Check(uniform.Left == 7 && uniform.Top == 7 && uniform.Right == 7 && uniform.Bottom == 7,
            "UiInsets(all) sets all four sides");
        UiInsets sides = new UiInsets(1, 2, 3, 4);
        Check(sides.Left == 1 && sides.Top == 2 && sides.Right == 3 && sides.Bottom == 4,
            "UiInsets(left, top, right, bottom) sets each side");

        UiRect emptyRect = UiRect.Empty;
        Check(emptyRect.X == 0 && emptyRect.Y == 0 && emptyRect.Width == 0 && emptyRect.Height == 0 &&
              emptyRect.IsEmpty,
            "UiRect.Empty is (0, 0, 0, 0) and IsEmpty");
        UiRect rect = new UiRect(10, 20, 30, 40);
        Check(rect.X == 10 && rect.Y == 20 && rect.Width == 30 && rect.Height == 40 && !rect.IsEmpty,
            "UiRect keeps position and size");
        Check(new UiRect(5, 5, 0, 10).IsEmpty && new UiRect(5, 5, 10, -1).IsEmpty,
            "UiRect.IsEmpty is true when either side is <= 0");

        UiRect same = new UiRect(10, 20, 30, 40);
        Check(rect == same && !(rect != same), "UiRect == compares all four fields");
        Check(rect.Equals(same) && rect.Equals((object)same) && rect.GetHashCode() == same.GetHashCode(),
            "UiRect Equals and GetHashCode agree for equal rects");
        Check(rect != new UiRect(11, 20, 30, 40) && rect != new UiRect(10, 21, 30, 40) &&
              rect != new UiRect(10, 20, 31, 40) && rect != new UiRect(10, 20, 30, 41),
            "UiRect != sees a change in any field");
        Check(!rect.Equals(new UiRect(11, 20, 30, 40)) && !rect.Equals("not a rect"),
            "UiRect Equals rejects a different value and a foreign type");
        Check(default(UiRect) == UiRect.Empty, "default(UiRect) equals UiRect.Empty");
    }

    private static void CheckEnums()
    {
        Check((int)UiAnchor.TopLeft == 0 && (int)UiAnchor.Top == 1 && (int)UiAnchor.TopRight == 2 &&
              (int)UiAnchor.CenterLeft == 3 && (int)UiAnchor.Center == 4 && (int)UiAnchor.CenterRight == 5 &&
              (int)UiAnchor.BottomLeft == 6 && (int)UiAnchor.Bottom == 7 && (int)UiAnchor.BottomRight == 8,
            "UiAnchor has the nine positions in row-major order");
        Check((int)UiZMode.Auto == 0 && (int)UiZMode.HardcodedTop == 1 &&
              (int)UiZMode.HardcodedBottom == 2,
            "UiZMode has Auto, HardcodedTop and HardcodedBottom");
        Check(Enum.GetValues<UiHorizontalAnchor>().Length == 5 &&
              (int)UiHorizontalAnchor.None == 0 && (int)UiHorizontalAnchor.Left == 1 &&
              (int)UiHorizontalAnchor.Right == 2 && (int)UiHorizontalAnchor.Stretch == 3 &&
              (int)UiHorizontalAnchor.Center == 4,
            "UiHorizontalAnchor has None, Left, Right, Stretch and Center");
        Check(Enum.GetValues<UiVerticalAnchor>().Length == 5 &&
              (int)UiVerticalAnchor.None == 0 && (int)UiVerticalAnchor.Top == 1 &&
              (int)UiVerticalAnchor.Bottom == 2 && (int)UiVerticalAnchor.Stretch == 3 &&
              (int)UiVerticalAnchor.Center == 4,
            "UiVerticalAnchor has None, Top, Bottom, Stretch and Center");
        Check(Enum.GetValues<UiViewState>().Length == 7 &&
              Enum.GetValues<UiAvailability>().Length == 3 &&
              Enum.GetValues<UiCloseReason>().Length == 4,
            "UiViewState, UiAvailability and UiCloseReason carry the contract members");
        Check(typeof(GamePhase).IsPublic &&
              (int)GamePhase.Unknown == 0 && (int)GamePhase.Launcher == 1 &&
              (int)GamePhase.MainMenu == 2 && (int)GamePhase.InGame == 3,
            "GamePhase is public with its four contract values");
    }

    private static void Check1920x1080()
    {
        UiLayout layout = UiLayout.For(new UiSize(1920, 1080));
        Check(layout.ClientArea.Width == 1920 && layout.ClientArea.Height == 1080,
            "UiLayout.For keeps the client area snapshot");
        Expect(layout.Fill(), 0, 0, 1920, 1080, "Fill() on 1920x1080");
        Expect(layout.Fill(8), 8, 8, 1904, 1064, "Fill(8) on 1920x1080");
        Expect(layout.Fill(new UiInsets(10, 20, 30, 40)), 10, 20, 1880, 1020,
            "Fill(insets) on 1920x1080");
        Expect(layout.TopBar(44, 8), 8, 8, 1904, 44, "TopBar(44, 8) on 1920x1080");
        Expect(layout.BottomBar(44, 8), 8, 1028, 1904, 44, "BottomBar(44, 8) on 1920x1080");
        Expect(layout.LeftDrawer(300, 16), 16, 16, 300, 1048, "LeftDrawer(300, 16) on 1920x1080");
        Expect(layout.RightDrawer(300, 16), 1604, 16, 300, 1048,
            "RightDrawer(300, 16) on 1920x1080");
        Expect(layout.Center(300, 190), 810, 445, 300, 190, "Center(300, 190) on 1920x1080");
        Expect(layout.Center(new UiSize(300, 190)), 810, 445, 300, 190,
            "Center(UiSize) matches Center(width, height)");
        Expect(layout.TopBar(2000, 0), 0, 0, 1920, 1080, "TopBar clamps height to the client height");
        Expect(layout.LeftDrawer(5000, 0), 0, 0, 1920, 1080,
            "LeftDrawer clamps width to the client width");
    }

    private static void Check1280x720()
    {
        UiLayout layout = UiLayout.For(new UiSize(1280, 720));
        Expect(layout.Fill(), 0, 0, 1280, 720, "Fill() on 1280x720");
        Expect(layout.Fill(10), 10, 10, 1260, 700, "Fill(10) on 1280x720");
        Expect(layout.TopBar(40), 0, 0, 1280, 40, "TopBar(40) on 1280x720");
        Expect(layout.BottomBar(40), 0, 680, 1280, 40, "BottomBar(40) on 1280x720");
        Expect(layout.LeftDrawer(200), 0, 0, 200, 720, "LeftDrawer(200) on 1280x720");
        Expect(layout.RightDrawer(200), 1080, 0, 200, 720, "RightDrawer(200) on 1280x720");
        Expect(layout.Center(400, 200), 440, 260, 400, 200, "Center(400, 200) on 1280x720");
        Expect(layout.Center(401, 201), 439, 259, 401, 201,
            "Center of an odd remainder floors and puts the extra pixel right/bottom");
        Expect(layout.Anchored(UiAnchor.TopRight, 240, 36, 12), 1028, 12, 240, 36,
            "Anchored(TopRight, 240, 36, 12) on 1280x720");
        Expect(layout.Anchored(UiAnchor.Center, 240, 36, 12), 520, 342, 240, 36,
            "Anchored(Center, 240, 36, 12) on 1280x720");
    }

    private static void CheckOddCentering()
    {
        UiLayout layout = UiLayout.For(new UiSize(101, 101));
        Expect(layout.Center(40, 40), 30, 30, 40, 40,
            "Center(40, 40) in 101x101 floors to 30, 30 (extra pixel right/bottom)");
        Expect(layout.Center(40, 40, 5, -5), 35, 25, 40, 40, "Center offsets move the rect");
        Expect(layout.Center(40, 40, 1000, 1000), 61, 61, 40, 40,
            "Center offsets clamp at the client edge");
        Expect(layout.Center(40, 40, -1000, -1000), 0, 0, 40, 40,
            "Negative Center offsets clamp at the origin");
        Expect(layout.Center(500, 500), 0, 0, 101, 101,
            "Center clamps an oversized size to the client area");
        Expect(layout.Center(0, 40), 0, 0, 0, 0, "Center with zero width is Empty");
        Expect(layout.Center(-10, 40), 0, 0, 0, 0, "Center with negative width is Empty");
        Expect(layout.Center(40, 0), 0, 0, 0, 0, "Center with zero height is Empty");
        Expect(layout.Center(40, -5), 0, 0, 0, 0, "Center with negative height is Empty");
        Expect(layout.Anchored(UiAnchor.Center, 41, 21, 0), 30, 40, 41, 21,
            "Anchored Center on 101x101 floors the available remainder");
    }

    private static void CheckOversizedAndNegativeMargins()
    {
        UiLayout layout = UiLayout.For(new UiSize(1920, 1080));
        Expect(layout.Fill(960), 0, 0, 0, 0, "Fill(960) on 1920 leaves no width and is Empty");
        Expect(layout.Fill(961), 0, 0, 0, 0, "Fill(961) on 1920 is Empty");
        Expect(layout.Fill(2000), 0, 0, 0, 0, "Fill(2000) is Empty");
        Expect(layout.Fill(new UiInsets(1920, 0, 0, 0)), 0, 0, 0, 0,
            "Fill with a full-width left inset is Empty");
        Expect(layout.Fill(new UiInsets(0, 1080, 0, 0)), 0, 0, 0, 0,
            "Fill with a full-height top inset is Empty");
        Expect(layout.TopBar(44, 540), 0, 0, 0, 0, "TopBar with margins that consume the height is Empty");
        Expect(layout.LeftDrawer(300, 600), 0, 0, 0, 0,
            "LeftDrawer with margins that consume the height is Empty");
        Expect(layout.Anchored(UiAnchor.Center, 100, 100, new UiInsets(1000, 0, 1000, 0)),
            0, 0, 0, 0, "Anchored with oversized insets is Empty");
        Expect(layout.Clamp(new UiRect(0, 0, 100, 100), 960), 0, 0, 0, 0,
            "Clamp with oversized margin is Empty");

        Expect(layout.Fill(-10), 0, 0, 1920, 1080, "Fill with a negative margin clamps to 0");
        Expect(layout.Fill(new UiInsets(-1, -2, -3, -4)), 0, 0, 1920, 1080,
            "Fill with negative insets clamps each side to 0");
        Expect(layout.TopBar(44, -5), 0, 0, 1920, 44, "TopBar with a negative margin clamps to 0");
        Expect(layout.BottomBar(44, -5), 0, 1036, 1920, 44,
            "BottomBar with a negative margin clamps to 0");
        Expect(layout.LeftDrawer(300, -5), 0, 0, 300, 1080,
            "LeftDrawer with a negative margin clamps to 0");
        Expect(layout.RightDrawer(300, -5), 1620, 0, 300, 1080,
            "RightDrawer with a negative margin clamps to 0");
        Expect(layout.TopBar(0), 0, 0, 0, 0, "TopBar with zero height is Empty");
        Expect(layout.TopBar(-44), 0, 0, 0, 0, "TopBar with negative height is Empty");
        Expect(layout.BottomBar(0), 0, 0, 0, 0, "BottomBar with zero height is Empty");
        Expect(layout.LeftDrawer(0), 0, 0, 0, 0, "LeftDrawer with zero width is Empty");
        Expect(layout.RightDrawer(-10), 0, 0, 0, 0, "RightDrawer with negative width is Empty");
        Expect(layout.Anchored(UiAnchor.TopLeft, 0, 10, 0), 0, 0, 0, 0,
            "Anchored with zero width is Empty");
        Expect(layout.Anchored(UiAnchor.TopLeft, 10, -1, 0), 0, 0, 0, 0,
            "Anchored with negative height is Empty");
        Expect(layout.Anchored(UiAnchor.TopLeft, 100, 50, -10), 0, 0, 100, 50,
            "Anchored with a negative margin clamps it to 0");
    }

    private static void CheckAllAnchorsUniform()
    {
        UiLayout layout = UiLayout.For(new UiSize(1920, 1080));
        UiRect[] expected =
        {
            new UiRect(10, 10, 200, 100),    // TopLeft
            new UiRect(860, 10, 200, 100),   // Top
            new UiRect(1710, 10, 200, 100),  // TopRight
            new UiRect(10, 490, 200, 100),   // CenterLeft
            new UiRect(860, 490, 200, 100),  // Center
            new UiRect(1710, 490, 200, 100), // CenterRight
            new UiRect(10, 970, 200, 100),   // BottomLeft
            new UiRect(860, 970, 200, 100),  // Bottom
            new UiRect(1710, 970, 200, 100), // BottomRight
        };
        UiAnchor[] anchors = Enum.GetValues<UiAnchor>();
        bool all = anchors.Length == expected.Length;
        for (int index = 0; index < anchors.Length && all; ++index)
        {
            UiRect actual = layout.Anchored(anchors[index], 200, 100, 10);
            all = actual == expected[index];
            if (!all)
                Console.WriteLine($"    {anchors[index]}: expected {Format(expected[index])}, got {Format(actual)}");
        }
        Check(all, "all nine UiAnchor positions on 1920x1080 with a uniform margin of 10");
        Expect(layout.Anchored(UiAnchor.TopLeft, 5000, 5000, 10), 10, 10, 1900, 1060,
            "Anchored clamps an oversized width and height to the available box");
        Expect(layout.Anchored(UiAnchor.BottomRight, 5000, 5000, 10), 10, 10, 1900, 1060,
            "Anchored BottomRight clamps an oversized rect into the available box");
    }

    private static void CheckAllAnchorsInsets()
    {
        UiLayout layout = UiLayout.For(new UiSize(1000, 500));
        UiInsets insets = new UiInsets(5, 10, 15, 20);
        UiRect[] expected =
        {
            new UiRect(5, 10, 100, 50),    // TopLeft
            new UiRect(445, 10, 100, 50),  // Top
            new UiRect(885, 10, 100, 50),  // TopRight
            new UiRect(5, 220, 100, 50),   // CenterLeft
            new UiRect(445, 220, 100, 50), // Center
            new UiRect(885, 220, 100, 50), // CenterRight
            new UiRect(5, 430, 100, 50),   // BottomLeft
            new UiRect(445, 430, 100, 50), // Bottom
            new UiRect(885, 430, 100, 50), // BottomRight
        };
        UiAnchor[] anchors = Enum.GetValues<UiAnchor>();
        bool all = anchors.Length == expected.Length;
        for (int index = 0; index < anchors.Length && all; ++index)
        {
            UiRect actual = layout.Anchored(anchors[index], 100, 50, insets);
            all = actual == expected[index];
            if (!all)
                Console.WriteLine($"    {anchors[index]}: expected {Format(expected[index])}, got {Format(actual)}");
        }
        Check(all, "all nine UiAnchor positions with four different inset sides");

        Expect(layout.Anchored(UiAnchor.Center, 100, 50, new UiInsets(-5, -5, -5, -5)),
            450, 225, 100, 50, "Anchored with negative insets clamps them to 0");
    }

    private static void CheckFractionAndPercent()
    {
        UiLayout layout = UiLayout.For(new UiSize(1920, 1080));
        Expect(layout.Fraction(0, 0, 1, 1), 0, 0, 1920, 1080,
            "Fraction(0, 0, 1, 1) covers the client area");
        Expect(layout.Fraction(0.5, 0.25, 0.25, 0.5), 960, 270, 480, 540,
            "Fraction(0.5, 0.25, 0.25, 0.5) on 1920x1080");
        UiRect left = layout.Fraction(0, 0, 1.0 / 3.0, 1);
        UiRect middle = layout.Fraction(1.0 / 3.0, 0, 1.0 / 3.0, 1);
        UiRect third = layout.Fraction(2.0 / 3.0, 0, 1.0 / 3.0, 1);
        Check(left.X + left.Width == middle.X && middle.X + middle.Width == third.X &&
              left.Width == 640 && middle.X == 640 && third.X == 1280 && third.Width == 640,
            "adjacent thirds share edges at 640-pixel boundaries with no gap");

        UiLayout small = UiLayout.For(new UiSize(10, 10));
        Expect(small.Fraction(0.05, 0.05, 0.45, 0.45), 1, 1, 4, 4,
            "Fraction rounds half away from zero (0.5 rounds to 1)");
        UiLayout five = UiLayout.For(new UiSize(5, 5));
        Expect(five.Fraction(0.5, 0.5, 0.5, 0.5), 3, 3, 2, 2,
            "Fraction rounds 2.5 up to 3 (half away from zero, not bankers)");
        Expect(layout.Fraction(-0.5, -0.5, 2, 2), 0, 0, 1920, 1080,
            "Fraction clamps every fraction to [0, 1]");
        Expect(layout.Fraction(0.75, 0, 0.5, 1), 1440, 0, 480, 1080,
            "Fraction clamps the right edge to the client width");
        Expect(layout.Fraction(0.5, 0.5, 0, 0.5), 0, 0, 0, 0,
            "Fraction with zero width is Empty");
        Expect(layout.Fraction(0.5, 0.5, -0.25, 0.5), 0, 0, 0, 0,
            "Fraction with a negative width clamps to zero and is Empty");
        Expect(layout.Fraction(1, 0, 0.5, 1), 0, 0, 0, 0,
            "Fraction starting at 1 has zero width and is Empty");

        Expect(layout.Percent(25, 25, 50, 50), 480, 270, 960, 540,
            "Percent(25, 25, 50, 50) on 1920x1080");
        Check(layout.Percent(12.5, 20, 30, 40) == layout.Fraction(0.125, 0.2, 0.3, 0.4),
            "Percent matches Fraction divided by 100");
        Expect(layout.Percent(-10, -10, 50, 50), 0, 0, 960, 540,
            "Percent clamps negative values to 0");
        Expect(layout.Percent(50, 50, 100, 100), 960, 540, 960, 540,
            "Percent clamps oversized width to the right and bottom edges");
        UiLayout percentSmall = UiLayout.For(new UiSize(10, 10));
        Expect(percentSmall.Percent(5, 5, 45, 45), 1, 1, 4, 4,
            "Percent(5, 5, 45, 45) on 10x10 rounds half away from zero");
        Expect(layout.Percent(0, 0, 0, 50), 0, 0, 0, 0, "Percent with zero width is Empty");
    }

    private static void CheckClamp()
    {
        UiLayout layout = UiLayout.For(new UiSize(1920, 1080));
        Expect(layout.Clamp(new UiRect(100, 100, 300, 200)), 100, 100, 300, 200,
            "Clamp leaves an inside rect unchanged");
        Expect(layout.Clamp(new UiRect(-50, -25, 300, 200)), 0, 0, 300, 200,
            "Clamp moves a negative origin to (0, 0)");
        Expect(layout.Clamp(new UiRect(1800, 1000, 300, 200)), 1620, 880, 300, 200,
            "Clamp pulls a rect back from the right and bottom edges");
        Expect(layout.Clamp(new UiRect(100, 100, 3000, 2000)), 0, 0, 1920, 1080,
            "Clamp shrinks an oversized rect to the client area");
        Expect(layout.Clamp(new UiRect(0, 0, 300, 200), 10), 10, 10, 300, 200,
            "Clamp with a margin moves the rect inside the margin");
        Expect(layout.Clamp(new UiRect(5000, 5000, 300, 200), 10), 1610, 870, 300, 200,
            "Clamp with a margin stops at the margin edge");
        Expect(layout.Clamp(new UiRect(0, 0, 300, 200), new UiInsets(5, 10, 15, 20)),
            5, 10, 300, 200, "Clamp with insets honors each side");
        Expect(layout.Clamp(new UiRect(0, 0, 5000, 5000), new UiInsets(5, 10, 15, 20)),
            5, 10, 1900, 1050, "Clamp with insets shrinks an oversized rect inside the insets");
        Expect(layout.Clamp(new UiRect(10, 10, 0, 100)), 0, 0, 0, 0,
            "Clamp with zero width is Empty");
        Expect(layout.Clamp(new UiRect(10, 10, 100, -5)), 0, 0, 0, 0,
            "Clamp with negative height is Empty");
        Expect(layout.Clamp(new UiRect(-50, -25, 300, 200), -10), 0, 0, 300, 200,
            "Clamp with a negative margin clamps it to 0");
        Expect(layout.Clamp(new UiRect(10, 10, 100, 100), 1000), 0, 0, 0, 0,
            "Clamp with margins that consume the area is Empty");
    }

    private static void CheckEmptyClientArea()
    {
        UiSize[] emptySizes =
        {
            UiSize.Empty,
            new UiSize(0, 1080),
            new UiSize(1920, 0),
            new UiSize(-1920, 1080),
            new UiSize(1920, -1080),
        };
        bool allEmpty = true;
        string? what = null;
        foreach (UiSize size in emptySizes)
        {
            UiLayout layout = UiLayout.For(size);
            UiRect[] results =
            {
                layout.Fill(),
                layout.Fill(5),
                layout.Fill(new UiInsets(1, 2, 3, 4)),
                layout.TopBar(44, 0),
                layout.BottomBar(44, 0),
                layout.LeftDrawer(300, 0),
                layout.RightDrawer(300, 0),
                layout.Center(100, 100),
                layout.Center(new UiSize(100, 100)),
                layout.Anchored(UiAnchor.TopLeft, 100, 100),
                layout.Anchored(UiAnchor.Center, 100, 100, 4),
                layout.Fraction(0, 0, 1, 1),
                layout.Percent(0, 0, 100, 100),
                layout.Clamp(new UiRect(0, 0, 100, 100)),
                layout.Clamp(new UiRect(0, 0, 100, 100), 4),
            };
            foreach (UiRect result in results)
            {
                if (!result.IsEmpty && result != UiRect.Empty)
                {
                    allEmpty = false;
                    what = Format(size) + " -> " + Format(result);
                    break;
                }
            }
            if (!allEmpty)
                break;
        }
        Check(allEmpty, "an empty or negative client area makes every helper return Empty" +
            (what is null ? string.Empty : " (" + what + ")"));
    }

    private static void CheckInvariantSweep()
    {
        int[] widths = { 1, 2, 3, 7, 100, 101, 1280, 1920 };
        int[] heights = { 1, 2, 5, 50, 720, 1080 };
        bool valid = true;
        string? what = null;
        foreach (int width in widths)
        {
            foreach (int height in heights)
            {
                UiLayout layout = UiLayout.For(new UiSize(width, height));
                var results = new (string Name, UiRect Rect)[]
                {
                    ("Fill", layout.Fill(3)),
                    ("Fill0", layout.Fill()),
                    ("TopBar", layout.TopBar(44, 3)),
                    ("BottomBar", layout.BottomBar(44, 3)),
                    ("LeftDrawer", layout.LeftDrawer(30, 3)),
                    ("RightDrawer", layout.RightDrawer(30, 3)),
                    ("Center", layout.Center(17, 9, 5, -5)),
                    ("Anchored", layout.Anchored(UiAnchor.BottomRight, 17, 9, 3)),
                    ("Fraction", layout.Fraction(0.1, 0.2, 0.3, 0.4)),
                    ("Percent", layout.Percent(25, 25, 50, 50)),
                    ("Clamp", layout.Clamp(new UiRect(-20, 30, 50, 40), 3)),
                };
                foreach ((string name, UiRect rect) in results)
                {
                    if (rect.IsEmpty)
                        continue;
                    bool inside = rect.Width > 0 && rect.Height > 0 &&
                        rect.X >= 0 && rect.Y >= 0 &&
                        rect.Width <= width && rect.Height <= height &&
                        rect.X <= width - rect.Width && rect.Y <= height - rect.Height;
                    if (inside)
                        continue;
                    valid = false;
                    what = $"{name} for {width}x{height} gave {Format(rect)}";
                    break;
                }
                if (!valid)
                    break;
            }
            if (!valid)
                break;
        }
        Check(valid, "every non-empty result stays inside the client area across a size sweep" +
            (what is null ? string.Empty : " (" + what + ")"));
    }

    private static void Expect(UiRect actual, int x, int y, int width, int height, string what)
    {
        UiRect expected = new UiRect(x, y, width, height);
        Check(actual == expected, what + " = " + Format(expected) +
            (actual == expected ? string.Empty : ", got " + Format(actual)));
    }

    private static string Format(UiRect rect) =>
        "(" + rect.X + ", " + rect.Y + ", " + rect.Width + ", " + rect.Height + ")";

    private static string Format(UiSize size) => size.Width + "x" + size.Height;

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine("  ok    " + what);
            return;
        }
        ++_failures;
        Console.WriteLine("  FAIL  " + what);
    }
}
