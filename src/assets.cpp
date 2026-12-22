#include "assets.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

void Assets::Load() {
    fs::path dir = fs::path(root_) / "sprites";
    std::error_code ec;
    if (!fs::exists(dir, ec)) return;   // no sprites folder is fine

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (entry.is_regular_file() && ext == ".png") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        Texture2D tex = LoadTexture(file.string().c_str());
        if (!IsTextureValid(tex)) {
            std::cerr << "Could not load sprite " << file.generic_string() << "\n";
            continue;
        }
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        sprites_[file.stem().string()] = tex;
    }
}

void Assets::Unload() {
    for (auto& kv : sprites_) UnloadTexture(kv.second);
    sprites_.clear();
}

bool Assets::DrawSprite(const std::string& name, Vector2 center, float size, Color tint) const {
    auto it = sprites_.find(name);
    if (it == sprites_.end()) return false;
    const Texture2D& t = it->second;
    Rectangle src{0, 0, (float)t.width, (float)t.height};
    Rectangle dst{center.x - size / 2, center.y - size / 2, size, size};
    DrawTexturePro(t, src, dst, Vector2{0, 0}, 0.0f, tint);
    return true;
}
