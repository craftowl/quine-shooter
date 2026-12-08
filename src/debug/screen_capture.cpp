#include "debug/screen_capture.h"

#ifdef DEBUG

#include <cassert>
#include <cstddef>
#include <utility>

#include "raylib.h"

namespace stg::debug {

bool capture_screen(const char* path) {
    Image image = LoadImageFromScreen();
    if (image.data == nullptr) {
        TraceLog(LOG_ERROR, "SCENE: Failed to read the screen for %s", path);
        return false;
    }
    // ソフトウェア描画（rlsw）の画面は、上下が逆さまで、赤と青が入れ替わって読める（ADR 0010 の試した結果）
    ImageFlipVertical(&image);
    assert(image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char* const pixels = static_cast<unsigned char*>(image.data);
    const std::size_t count = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    for (std::size_t i = 0; i < count; ++i) {
        std::swap(pixels[i * 4], pixels[i * 4 + 2]);
    }
    const bool exported = ExportImage(image, path);
    UnloadImage(image);
    if (!exported) {
        TraceLog(LOG_ERROR, "SCENE: Failed to write %s", path);
        return false;
    }
    return true;
}

}  // namespace stg::debug

#endif  // DEBUG
