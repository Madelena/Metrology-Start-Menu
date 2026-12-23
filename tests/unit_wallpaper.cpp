// =============================================================================
// WALLPAPER CROP TESTS
// =============================================================================
// Pins where CropWallpaper puts the desktop wallpaper for each of Windows'
// positions, and where Start's rect lands in it; included by run.cpp.


// PIXEL RECT CHECKER
// Checks that `actual` matches `expected` to a millionth of a pixel, naming
// `what` in a failure.
static void CheckRect(PixelRect const& actual, PixelRect const& expected,
                      char const* what, int line) {
    g_test.checks++;
    double off = (std::max)({std::abs(actual.x - expected.x),
                             std::abs(actual.y - expected.y),
                             std::abs(actual.w - expected.w),
                             std::abs(actual.h - expected.h)});
    if (off > 1e-6) {
        char text[200];
        snprintf(text, sizeof text, "%s is %g,%g %gx%g, expected %g,%g %gx%g",
                 what, actual.x, actual.y, actual.w, actual.h, expected.x,
                 expected.y, expected.w, expected.h);
        Fail(__FILE__, line, text);
    }
}


// FILL CROP TEST
// Checks that Fill covers the monitor, its overflow split evenly with the
// odd pixel on the left, and maps Start into the scaled image.
TEST(CropWallpaper_Fill) {
    RECT monitor{0, 0, 1920, 1200};
    WallpaperCrop crop = CropWallpaper(DWPOS_FILL, 1920, 1080, monitor,
                                       monitor, {0, 600, 640, 1200});
    // 1920x1080 at 1200/1080 is 2133.33 wide, rounded to 2133.
    CheckRect(crop.image, {-107, 0, 2133, 1200}, "image", __LINE__);
    double k = 1920.0 / 2133;
    CheckRect(crop.start, {107 * k, 540, 640 * k, 540}, "start", __LINE__);
}


// FIT CROP TEST
// Checks that Fit shows the whole image centered on a monitor right of the
// primary, with bars above and below, which Start reaches into.
TEST(CropWallpaper_Fit) {
    RECT monitor{1920, 0, 3840, 1200};
    WallpaperCrop crop = CropWallpaper(DWPOS_FIT, 1920, 1080, monitor,
                                       monitor, {1920, 0, 2720, 600});
    CheckRect(crop.image, {1920, 60, 1920, 1080}, "image", __LINE__);
    CheckRect(crop.start, {0, -60, 800, 600}, "start", __LINE__);
}


// STRETCH CROP TEST
// Checks that Stretch takes the monitor's rect whatever the image's shape,
// scaling Start differently across and down.
TEST(CropWallpaper_Stretch) {
    RECT monitor{0, 0, 2560, 1440};
    WallpaperCrop crop = CropWallpaper(DWPOS_STRETCH, 1280, 1024, monitor,
                                       monitor, {0, 840, 1280, 1440});
    CheckRect(crop.image, {0, 0, 2560, 1440}, "image", __LINE__);
    double ky = 1024.0 / 1440;
    CheckRect(crop.start, {0, 840 * ky, 640, 600 * ky}, "start", __LINE__);
}


// CENTER CROP TEST
// Checks that Center keeps the image's size, its offset rounded down both
// for a smaller image and for one larger than the monitor.
TEST(CropWallpaper_Center) {
    RECT monitor{0, 0, 1920, 1080};
    WallpaperCrop crop = CropWallpaper(DWPOS_CENTER, 1000, 501, monitor,
                                       monitor, {0, 480, 640, 1080});
    CheckRect(crop.image, {460, 289, 1000, 501}, "image", __LINE__);
    CheckRect(crop.start, {-460, 191, 640, 600}, "start", __LINE__);

    crop = CropWallpaper(DWPOS_CENTER, 2001, 1081, monitor, monitor,
                         {0, 480, 640, 1080});
    CheckRect(crop.image, {-41, -1, 2001, 1081}, "large image", __LINE__);
    CheckRect(crop.start, {41, 481, 640, 600}, "large start", __LINE__);
}


// TILE CROP TEST
// Checks that Tile starts its first copy at the monitor's top-left, here
// left of the primary, and wraps Start's corner into that copy.
TEST(CropWallpaper_Tile) {
    RECT monitor{-1280, 0, 0, 1024};
    WallpaperCrop crop = CropWallpaper(DWPOS_TILE, 300, 200, monitor, monitor,
                                       {-1000, 424, -360, 1024});
    CheckRect(crop.image, {-1280, 0, 300, 200}, "image", __LINE__);
    // 280 and 424 from the first copy's corner: 280 and 24 into a copy.
    CheckRect(crop.start, {280, 24, 640, 600}, "start", __LINE__);
}


// SPAN CROP TEST
// Checks that Span fills the virtual screen, here with a negative origin
// from a monitor left of and above the primary, and maps Start on the
// primary into it.
TEST(CropWallpaper_SpanNegativeOrigin) {
    RECT primary{0, 0, 2560, 1440};
    RECT screen{-1920, -200, 2560, 1440};
    WallpaperCrop crop = CropWallpaper(DWPOS_SPAN, 3840, 1080, primary, screen,
                                       {0, 840, 640, 1440});
    // 1640/1080 is the larger scale: 3840 becomes 5831.1, rounded to 5831,
    // overflowing the 4480 across by 1351, 676 of it on the left.
    CheckRect(crop.image, {-2596, -200, 5831, 1640}, "image", __LINE__);
    double kx = 3840.0 / 5831, ky = 1080.0 / 1640;
    CheckRect(crop.start, {2596 * kx, 1040 * ky, 640 * kx, 600 * ky}, "start",
              __LINE__);
}


// EMPTY IMAGE CROP TEST
// Checks that an image with no size crops to nothing rather than dividing
// by zero.
TEST(CropWallpaper_EmptyImage) {
    RECT monitor{0, 0, 1920, 1080};
    WallpaperCrop crop =
        CropWallpaper(DWPOS_FILL, 0, 1080, monitor, monitor, monitor);
    CheckRect(crop.image, {}, "image", __LINE__);
    CheckRect(crop.start, {}, "start", __LINE__);
}
