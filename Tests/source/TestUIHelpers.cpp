#include <doctest/doctest.h>
#include "UI/UIHelpers.h"

TEST_SUITE("UIHelpers")
{
    TEST_CASE("ScaleAlpha and WithAlpha clamp and preserve RGB channels")
    {
        const Color base{120, 200, 255, 200};

        const Color half = UIHelpers::ScaleAlpha(base, 0.5f);
        CHECK(half.r == 120);
        CHECK(half.g == 200);
        CHECK(half.b == 255);
        CHECK(half.a == 100);

        CHECK(UIHelpers::ScaleAlpha(base, -1.0f).a == 0);
        CHECK(UIHelpers::ScaleAlpha(base, 2.5f).a == 200);

        const Color custom = UIHelpers::WithAlpha(base, 42);
        CHECK(custom.r == 120);
        CHECK(custom.g == 200);
        CHECK(custom.b == 255);
        CHECK(custom.a == 42);
    }

    TEST_CASE("MixColor interpolates cleanly and clamps t")
    {
        const Color a{0, 100, 200, 100};
        const Color b{100, 200, 100, 200};

        const Color mid = UIHelpers::MixColor(a, b, 0.5f);
        CHECK(mid.r == 50);
        CHECK(mid.g == 150);
        CHECK(mid.b == 150);
        CHECK(mid.a == 150);

        CHECK(UIHelpers::MixColor(a, b, -0.5f).r == 0);
        CHECK(UIHelpers::MixColor(a, b, 2.0f).r == 100);
    }

    TEST_CASE("SmoothStep handles unit and ranged inputs")
    {
        CHECK(UIHelpers::SmoothStep(0.0f) == doctest::Approx(0.0f));
        CHECK(UIHelpers::SmoothStep(0.5f) == doctest::Approx(0.5f));
        CHECK(UIHelpers::SmoothStep(1.0f) == doctest::Approx(1.0f));
        CHECK(UIHelpers::SmoothStep(-1.0f) == doctest::Approx(0.0f));
        CHECK(UIHelpers::SmoothStep(2.0f) == doctest::Approx(1.0f));

        CHECK(UIHelpers::SmoothStep(2.0f, 6.0f, 4.0f) == doctest::Approx(0.5f));
        CHECK(UIHelpers::SmoothStep(5.0f, 5.0f, 5.0f) == doctest::Approx(1.0f));
        CHECK(UIHelpers::SmoothStep(5.0f, 5.0f, 4.0f) == doctest::Approx(0.0f));
    }

    TEST_CASE("TruncateText, FormatCommas, FormatTimeMMSS, and ContainsPoint behave accurately")
    {
        CHECK(UIHelpers::TruncateText("HELLO", 10) == "HELLO");
        CHECK(UIHelpers::TruncateText("HELLO WORLD", 8) == "HELLO...");
        CHECK(UIHelpers::TruncateText("HELLO", 3) == "HEL");

        CHECK(UIHelpers::FormatCommas(0) == "0");
        CHECK(UIHelpers::FormatCommas(999) == "999");
        CHECK(UIHelpers::FormatCommas(1234) == "1,234");
        CHECK(UIHelpers::FormatCommas(1234567u) == "1,234,567");
        CHECK(UIHelpers::FormatCommas(-50) == "0");

        CHECK(UIHelpers::FormatTimeMMSS(0) == "00:00");
        CHECK(UIHelpers::FormatTimeMMSS(65) == "01:05");
        CHECK(UIHelpers::FormatTimeMMSS(3661.8f) == "61:01");
        CHECK(UIHelpers::FormatTimeMMSS(-10.0f) == "00:00");

        CHECK(UIHelpers::ContainsPoint({100.0f, 200.0f}, {40.0f, 20.0f}, {100.0f, 200.0f}));
        CHECK(UIHelpers::ContainsPoint({100.0f, 200.0f}, {40.0f, 20.0f}, {120.0f, 210.0f}));
        CHECK_FALSE(UIHelpers::ContainsPoint({100.0f, 200.0f}, {40.0f, 20.0f}, {121.0f, 200.0f}));
    }
}
