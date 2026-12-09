#include "internal.hpp"

namespace bitsmap {

namespace detail {

static ColorRGBA hex_rgb(uint32_t rgb) {
    return {
        static_cast<uint8_t>((rgb >> 16) & 0xFF),
        static_cast<uint8_t>((rgb >> 8) & 0xFF),
        static_cast<uint8_t>(rgb & 0xFF),
        255
    };
}

static std::vector<ColorRGBA> from_hex_list(const uint32_t* data, size_t count) {
    std::vector<ColorRGBA> out;
    out.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        out.push_back(hex_rgb(data[i]));
    }
    return out;
}

static bool parse_hex_token(const std::string& tok, ColorRGBA& out) {
    std::string s = tok;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.erase(0, 2);
    if (s.size() != 6 && s.size() != 8) return false;
    for (char ch : s) {
        if (!std::isxdigit(static_cast<unsigned char>(ch))) return false;
    }
    auto byte_at = [&](size_t idx) -> uint8_t {
        auto hex_val = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            return 10 + (c - 'A');
        };
        return static_cast<uint8_t>((hex_val(s[idx]) << 4) | hex_val(s[idx + 1]));
    };
    out.r = byte_at(0);
    out.g = byte_at(2);
    out.b = byte_at(4);
    out.a = (s.size() == 8) ? byte_at(6) : 255;
    return true;
}

static void sort_palette_by_lightness(std::vector<ColorRGBA>& pal) {
    std::sort(pal.begin(), pal.end(), [](const ColorRGBA& a, const ColorRGBA& b) {
        Oklab la = srgb_to_oklab(a);
        Oklab lb = srgb_to_oklab(b);
        if (std::fabs(la.L - lb.L) > 1e-4f) return la.L < lb.L;
        if (std::fabs(la.a - lb.a) > 1e-4f) return la.a < lb.a;
        return la.b < lb.b;
    });
}

static uint32_t pack_rgb24(ColorRGBA c) {
    return (static_cast<uint32_t>(c.r) << 16) |
           (static_cast<uint32_t>(c.g) << 8) |
           static_cast<uint32_t>(c.b);
}

static void deduplicate_palette(std::vector<ColorRGBA>& pal) {
    std::vector<ColorRGBA> unique;
    unique.reserve(pal.size());
    for (const auto& c : pal) {
        bool dup = false;
        for (const auto& u : unique) {
            if (u.r == c.r && u.g == c.g && u.b == c.b) {
                dup = true;
                break;
            }
        }
        if (!dup) unique.push_back(c);
    }
    pal.swap(unique);
}

std::vector<ColorRGBA> quantize_oklab_kmeans(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold) {
    max_colors = std::clamp(max_colors, 2, 256);
    if (img.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    const int total_px = img.width * img.height;
    const int stride = std::max(1, total_px / 16384);

    struct Sample {
        Oklab lab;
        ColorRGBA rgb;
        uint32_t packed;
        int weight;
    };

    std::vector<uint32_t> raw_packed;
    raw_packed.reserve(static_cast<size_t>(total_px / stride) + 1);
    for (int i = 0; i < total_px; i += stride) {
        const uint8_t* p = &img.pixels[static_cast<size_t>(i) * 4];
        if (p[3] < alpha_threshold) continue;
        ColorRGBA c{ p[0], p[1], p[2], 255 };
        raw_packed.push_back(pack_rgb24(c));
    }

    if (raw_packed.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    // Aggregate identical colors into weighted samples for speed and accuracy
    std::sort(raw_packed.begin(), raw_packed.end());
    std::vector<Sample> samples;
    samples.reserve(std::min<size_t>(raw_packed.size(), 4096));
    for (size_t i = 0; i < raw_packed.size(); ) {
        uint32_t key = raw_packed[i];
        size_t j = i + 1;
        while (j < raw_packed.size() && raw_packed[j] == key) ++j;
        ColorRGBA c = hex_rgb(key);
        samples.push_back({ srgb_to_oklab(c), c, key, static_cast<int>(j - i) });
        i = j;
    }

    // If the image already has <= max_colors unique colors, return them directly
    if (static_cast<int>(samples.size()) <= max_colors) {
        std::vector<ColorRGBA> exact;
        exact.reserve(samples.size());
        for (const auto& s : samples) exact.push_back(s.rgb);
        sort_palette_by_lightness(exact);
        return exact;
    }

    // Deterministic K-means++ initialization (farthest weighted distance in Oklab)
    // Start with the most frequent color (tie-broken deterministically by packed RGB)
    size_t first_idx = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
        if (samples[i].weight > samples[first_idx].weight) {
            first_idx = i;
        }
    }

    std::vector<Oklab> centers;
    centers.reserve(static_cast<size_t>(max_colors));
    centers.push_back(samples[first_idx].lab);

    std::vector<float> min_dist_sq(samples.size(), std::numeric_limits<float>::max());
    for (int k = 1; k < max_colors; ++k) {
        const Oklab& last = centers.back();
        size_t best_idx = 0;
        double best_score = -1.0;

        for (size_t i = 0; i < samples.size(); ++i) {
            float d = oklab_dist_sq(samples[i].lab, last);
            if (d < min_dist_sq[i]) min_dist_sq[i] = d;
            // Weight slightly by sqrt(frequency) so outliers don't steal all slots,
            // while still preserving crisp accent/outline colors
            double score = static_cast<double>(min_dist_sq[i]) * std::sqrt(static_cast<double>(samples[i].weight));
            if (score > best_score) {
                best_score = score;
                best_idx = i;
            }
        }
        if (best_score <= 1e-12) break;
        centers.push_back(samples[best_idx].lab);
    }

    const int K = static_cast<int>(centers.size());
    std::vector<int> assign(samples.size(), 0);
    std::vector<double> sumL(K), sumA(K), sumB(K), sumW(K);

    // Lloyd iterations in Oklab
    constexpr int kMaxIters = 20;
    for (int iter = 0; iter < kMaxIters; ++iter) {
        std::fill(sumL.begin(), sumL.end(), 0.0);
        std::fill(sumA.begin(), sumA.end(), 0.0);
        std::fill(sumB.begin(), sumB.end(), 0.0);
        std::fill(sumW.begin(), sumW.end(), 0.0);

        int changed = 0;
        for (size_t i = 0; i < samples.size(); ++i) {
            const Oklab& s = samples[i].lab;
            int best_k = 0;
            float best_d = oklab_dist_sq(s, centers[0]);
            for (int k = 1; k < K; ++k) {
                float d = oklab_dist_sq(s, centers[k]);
                if (d < best_d) {
                    best_d = d;
                    best_k = k;
                }
            }
            if (assign[i] != best_k) {
                assign[i] = best_k;
                ++changed;
            }
            double w = static_cast<double>(samples[i].weight);
            sumL[best_k] += s.L * w;
            sumA[best_k] += s.a * w;
            sumB[best_k] += s.b * w;
            sumW[best_k] += w;
        }

        float max_shift = 0.0f;
        for (int k = 0; k < K; ++k) {
            if (sumW[k] > 0.0) {
                Oklab next{
                    static_cast<float>(sumL[k] / sumW[k]),
                    static_cast<float>(sumA[k] / sumW[k]),
                    static_cast<float>(sumB[k] / sumW[k])
                };
                max_shift = std::max(max_shift, oklab_dist_sq(centers[k], next));
                centers[k] = next;
            }
        }
        if (changed == 0 || max_shift < 1e-7f) break;
    }

    std::vector<ColorRGBA> pal;
    pal.reserve(K);
    for (int k = 0; k < K; ++k) {
        pal.push_back(oklab_to_srgb(centers[k], 255));
    }
    deduplicate_palette(pal);
    sort_palette_by_lightness(pal);
    return pal;
}

std::vector<ColorRGBA> quantize_median_cut(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold) {
    max_colors = std::clamp(max_colors, 2, 256);
    if (img.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    const int total_px = img.width * img.height;
    const int stride = std::max(1, total_px / 32768);

    std::vector<ColorRGBA> pixels;
    pixels.reserve(static_cast<size_t>(total_px / stride) + 1);
    for (int i = 0; i < total_px; i += stride) {
        const uint8_t* p = &img.pixels[static_cast<size_t>(i) * 4];
        if (p[3] < alpha_threshold) continue;
        pixels.push_back({ p[0], p[1], p[2], 255 });
    }

    if (pixels.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    struct Box {
        size_t begin = 0;
        size_t end = 0;
        int range_r = 0, range_g = 0, range_b = 0;
        int longest_axis = 0;
        float score = 0.0f;
    };

    auto compute_box = [&](size_t begin, size_t end) -> Box {
        Box b{};
        b.begin = begin;
        b.end = end;
        uint8_t min_r = 255, max_r = 0;
        uint8_t min_g = 255, max_g = 0;
        uint8_t min_b = 255, max_b = 0;
        for (size_t i = begin; i < end; ++i) {
            min_r = std::min(min_r, pixels[i].r); max_r = std::max(max_r, pixels[i].r);
            min_g = std::min(min_g, pixels[i].g); max_g = std::max(max_g, pixels[i].g);
            min_b = std::min(min_b, pixels[i].b); max_b = std::max(max_b, pixels[i].b);
        }
        b.range_r = max_r - min_r;
        b.range_g = max_g - min_g;
        b.range_b = max_b - min_b;
        // Perceptual axis weights (G > R > B)
        float wr = b.range_r * 0.299f;
        float wg = b.range_g * 0.587f;
        float wb = b.range_b * 0.114f;
        if (wg >= wr && wg >= wb) {
            b.longest_axis = 1;
            b.score = wg;
        } else if (wr >= wb) {
            b.longest_axis = 0;
            b.score = wr;
        } else {
            b.longest_axis = 2;
            b.score = wb;
        }
        // Favor boxes with both wide color span and significant pixel count
        b.score *= std::sqrt(static_cast<float>(end - begin));
        return b;
    };

    std::vector<Box> boxes;
    boxes.reserve(static_cast<size_t>(max_colors));
    boxes.push_back(compute_box(0, pixels.size()));

    while (static_cast<int>(boxes.size()) < max_colors) {
        size_t best_idx = boxes.size();
        float best_score = 0.0f;
        for (size_t i = 0; i < boxes.size(); ++i) {
            if (boxes[i].end - boxes[i].begin < 2) continue;
            if (boxes[i].range_r == 0 && boxes[i].range_g == 0 && boxes[i].range_b == 0) continue;
            if (boxes[i].score > best_score) {
                best_score = boxes[i].score;
                best_idx = i;
            }
        }
        if (best_idx == boxes.size()) break;

        Box target = boxes[best_idx];
        size_t mid = target.begin + (target.end - target.begin) / 2;
        int axis = target.longest_axis;
        std::nth_element(
            pixels.begin() + static_cast<std::ptrdiff_t>(target.begin),
            pixels.begin() + static_cast<std::ptrdiff_t>(mid),
            pixels.begin() + static_cast<std::ptrdiff_t>(target.end),
            [axis](const ColorRGBA& a, const ColorRGBA& b) {
                if (axis == 0) return a.r < b.r;
                if (axis == 1) return a.g < b.g;
                return a.b < b.b;
            }
        );

        boxes[best_idx] = compute_box(target.begin, mid);
        boxes.push_back(compute_box(mid, target.end));
    }

    std::vector<ColorRGBA> pal;
    pal.reserve(boxes.size());
    for (const auto& b : boxes) {
        if (b.end <= b.begin) continue;
        uint64_t sr = 0, sg = 0, sb = 0;
        for (size_t i = b.begin; i < b.end; ++i) {
            sr += pixels[i].r;
            sg += pixels[i].g;
            sb += pixels[i].b;
        }
        uint64_t n = b.end - b.begin;
        pal.push_back({
            static_cast<uint8_t>((sr + n / 2) / n),
            static_cast<uint8_t>((sg + n / 2) / n),
            static_cast<uint8_t>((sb + n / 2) / n),
            255
        });
    }
    deduplicate_palette(pal);
    sort_palette_by_lightness(pal);
    return pal;
}

} // namespace detail

const char* builtin_palette_name(BuiltinPalette palette) {
    switch (palette) {
        case BuiltinPalette::GameBoy:       return "Game Boy (DMG)";
        case BuiltinPalette::GameBoyPocket: return "Game Boy Pocket";
        case BuiltinPalette::OneBit:        return "1-Bit Monochrome";
        case BuiltinPalette::CGA4:          return "CGA 4-Color";
        case BuiltinPalette::NES:           return "NES (2C02)";
        case BuiltinPalette::C64:           return "Commodore 64";
        case BuiltinPalette::PICO8:         return "PICO-8";
        case BuiltinPalette::DB16:          return "DawnBringer 16";
        case BuiltinPalette::Sweetie16:     return "Sweetie 16";
        case BuiltinPalette::Endesga32:     return "Endesga 32";
        case BuiltinPalette::Doom:          return "Doom (PLAYPAL)";
        case BuiltinPalette::VGA16:         return "EGA / VGA 16";
        default:                            return "Unknown";
    }
}

std::vector<ColorRGBA> get_builtin_palette(BuiltinPalette palette) {
    using namespace detail;
    switch (palette) {
        case BuiltinPalette::GameBoy: {
            static constexpr uint32_t k[] = { 0x0F380F, 0x306230, 0x8BAC0F, 0x9BBC0F };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::GameBoyPocket: {
            static constexpr uint32_t k[] = { 0x1F1F1F, 0x5E5E5E, 0xA8A89A, 0xE3E6D8 };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::OneBit: {
            static constexpr uint32_t k[] = { 0x000000, 0xFFFFFF };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::CGA4: {
            static constexpr uint32_t k[] = { 0x000000, 0x55FFFF, 0xFF55FF, 0xFFFFFF };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::NES: {
            static constexpr uint32_t k[] = {
                0x545454, 0x001E74, 0x081090, 0x300088, 0x440064, 0x5C0030, 0x540400, 0x3C1800,
                0x202A00, 0x083A00, 0x004000, 0x003C00, 0x00323C, 0x000000,
                0x989698, 0x084CC4, 0x3032EC, 0x5C1EE4, 0x8814B0, 0xA01464, 0x982220, 0x783C00,
                0x545A00, 0x287200, 0x087C00, 0x007628, 0x006678,
                0xECEEEC, 0x4C9AEC, 0x787CEC, 0xB062EC, 0xE454EC, 0xEC58B4, 0xEC6A64, 0xD48820,
                0xA0AA00, 0x74C400, 0x4CD020, 0x38CC6C, 0x38B4CC, 0x3C3C3C,
                0xA8CCEC, 0xBCBCEC, 0xD4B2EC, 0xECAEEC, 0xECAED4, 0xECB4B0, 0xE4C490, 0xCCD278,
                0xB4DE78, 0xA8E290, 0x98E2B4, 0xA0D6E4, 0xA0A2A0
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::C64: {
            static constexpr uint32_t k[] = {
                0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
                0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::PICO8: {
            static constexpr uint32_t k[] = {
                0x000000, 0x1D2B53, 0x7E2553, 0x008751, 0xAB5236, 0x5F574F, 0xC2C3C7, 0xFFF1E8,
                0xFF004D, 0xFFA300, 0xFFEC27, 0x00E436, 0x29ADFF, 0x83769C, 0xFF77A8, 0xFFCCAA
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::DB16: {
            static constexpr uint32_t k[] = {
                0x140C1C, 0x442434, 0x30346D, 0x4E4A4E, 0x854C30, 0x346524, 0xD04648, 0x757161,
                0x597DCE, 0xD27D2C, 0x8595A1, 0x6DAA2C, 0xD2AA99, 0x6DC2CA, 0xDAD45E, 0xDEEED6
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Sweetie16: {
            static constexpr uint32_t k[] = {
                0x1A1C2C, 0x5D275D, 0xB13E53, 0xEF7D57, 0xFFCD75, 0xA7F070, 0x38B764, 0x257179,
                0x29366F, 0x3B5DC9, 0x41A6F6, 0x73EFF7, 0xF4F4F4, 0x94B0C2, 0x566C86, 0x333C57
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Endesga32: {
            static constexpr uint32_t k[] = {
                0xBE4A2F, 0xD77643, 0xEAD4AA, 0xE4A672, 0xB86F50, 0x733E39, 0x3E2731, 0xA22633,
                0xE43B44, 0xF77622, 0xFEAE34, 0xFEE761, 0x63C74D, 0x3E8948, 0x265C42, 0x193C3E,
                0x124E89, 0x0099DB, 0x2CE8F5, 0xFFFFFF, 0xC0CBDC, 0x8B9BB4, 0x5A6988, 0x3A4466,
                0x262B44, 0x181425, 0xFF0044, 0x68386C, 0xB55088, 0xF6757A, 0xE8B796, 0xC28569
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Doom: {
            // Curated iconic 32-color Doom PLAYPAL ramp (grays, reds, browns, greens, blues, flesh)
            static constexpr uint32_t k[] = {
                0x000000, 0x1F170B, 0x3B2B17, 0x573F23, 0x775733, 0x9B7347, 0xBF9763, 0xDFBF8B,
                0x272727, 0x474747, 0x6B6B6B, 0x8F8F8F, 0xB3B3B3, 0xD7D7D7, 0xFFFFFF, 0x430000,
                0x7B0000, 0xB30000, 0xEF0000, 0xFF4747, 0xFF9B9B, 0x13230B, 0x274717, 0x436B2B,
                0x679347, 0x8FBF6B, 0x000053, 0x00009B, 0x0000DF, 0x5353FF, 0xB39B00, 0xFFFF00
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::VGA16:
        default: {
            static constexpr uint32_t k[] = {
                0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
                0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
            };
            return from_hex_list(k, std::size(k));
        }
    }
}

std::vector<ColorRGBA> parse_palette_hex(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::string tok;
    auto flush = [&]() {
        if (tok.empty()) return;
        ColorRGBA c{};
        if (detail::parse_hex_token(tok, c)) {
            out.push_back(c);
        }
        tok.clear();
    };
    for (char ch : text) {
        if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',' || ch == ';') {
            flush();
        } else {
            tok.push_back(ch);
        }
    }
    flush();
    return out;
}

std::vector<ColorRGBA> parse_palette_gpl(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos) continue;
        if (line[pos] == '#') continue;
        if (line.rfind("GIMP", pos) == pos || line.rfind("Name:", pos) == pos || line.rfind("Columns:", pos) == pos) {
            continue;
        }
        std::istringstream ls(line.substr(pos));
        int r = -1, g = -1, b = -1;
        if (ls >> r >> g >> b) {
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                out.push_back({ static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255 });
            }
        }
    }
    return out;
}

std::vector<ColorRGBA> parse_palette_jasc(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::istringstream iss(text);
    std::string line;
    int header_lines = 0;
    while (std::getline(iss, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos) continue;
        if (header_lines == 0 && line.rfind("JASC-PAL", pos) == pos) {
            header_lines = 1;
            continue;
        }
        if (header_lines == 1) { // version "0100"
            header_lines = 2;
            continue;
        }
        if (header_lines == 2) { // count
            header_lines = 3;
            continue;
        }
        std::istringstream ls(line.substr(pos));
        int r = -1, g = -1, b = -1;
        if (ls >> r >> g >> b) {
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                out.push_back({ static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255 });
            }
        }
    }
    return out;
}

std::vector<ColorRGBA> parse_palette_auto(const std::string& text) {
    if (text.find("GIMP Palette") != std::string::npos) {
        return parse_palette_gpl(text);
    }
    if (text.find("JASC-PAL") != std::string::npos) {
        return parse_palette_jasc(text);
    }
    auto hex = parse_palette_hex(text);
    if (!hex.empty()) return hex;
    return parse_palette_gpl(text);
}

std::string export_palette_hex(const std::vector<ColorRGBA>& palette) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(palette.size() * 7);
    for (const auto& c : palette) {
        out.push_back(kHex[(c.r >> 4) & 0xF]);
        out.push_back(kHex[c.r & 0xF]);
        out.push_back(kHex[(c.g >> 4) & 0xF]);
        out.push_back(kHex[c.g & 0xF]);
        out.push_back(kHex[(c.b >> 4) & 0xF]);
        out.push_back(kHex[c.b & 0xF]);
        out.push_back('\n');
    }
    return out;
}

std::string export_palette_gpl(const std::vector<ColorRGBA>& palette, const std::string& name) {
    std::ostringstream oss;
    oss << "GIMP Palette\n";
    oss << "Name: " << name << "\n";
    oss << "Columns: 8\n#\n";
    for (size_t i = 0; i < palette.size(); ++i) {
        const auto& c = palette[i];
        oss << static_cast<int>(c.r) << ' '
            << static_cast<int>(c.g) << ' '
            << static_cast<int>(c.b) << "\tColor " << i << '\n';
    }
    return oss.str();
}

} // namespace bitsmap
