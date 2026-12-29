#include "robot_view.h"
#include "config.h"

namespace {
using namespace RobotView;

// A–F 机身与屏幕，G–J 金属与高光，K–N 菌盖、菌褶，点号透明。
constexpr uint32_t Colors[] = {
    0xF4FFFFU, 0xB6D8E8U, 0x527694U, 0x162740U, 0x36F5FFU, 0x078BAEU,
    Gold, 0xFF8B29U, 0xB85713U, 0xFFF6AEU, Violet, 0x9254ECU, 0x572CA7U, 0xFF82D4U,
};

// 小型行程绘制器。像素图只读，同行连续同色一次写入，无额外画布。
template<size_t H, size_t W>
void pixels(M5Canvas& cv, const char (&image)[H][W], int cx, int bottom, int sx, int sy) {
    const int left = cx - (int)(W - 1) * sx / 2;
    for (int row = 0; row < (int)H; ++row) {
        const char* line = image[row];
        for (int i = 0; i < (int)W - 1;) {
            const char key = line[i];
            int stop = i + 1;
            while (stop < (int)W - 1 && line[stop] == key) ++stop;
            if (key >= 'A' && key <= 'N') {
                cv.fillRect(left + i * sx, bottom - ((int)H - row) * sy,
                            (stop - i) * sx, sy, Colors[key - 'A']);
            }
            i = stop;
        }
    }
}

constexpr char Bot[][19] = {
    "........GG........",
    "........HH........",
    "........BC........",
    "....AAAAAAAAAA....",
    "...ABBBBBBBBBBA...",
    "..ABDDDDDDDDDDBB..",
    ".HABDDEEDDEEDDBBH.",
    ".GABDDEEDDEEDDBBG.",
    ".HABDDEEDDEEDDBBH.",
    "..ABDDDDDDDDDDBC..",
    "...BBBBBBBBBBBC...",
    ".....CCEEEECC.....",
    "....BAAAHHAAAB....",
    "....CBBHGGHBBC....",
    ".....CBBAABBC.....",
    "......CC..CC......",
    "....AAAA..AAAA....",
    "....EFFF..FFFE....",
};

constexpr char Medal[][13] = {
    "....GGGG....",
    "..GGJJJJGG..",
    ".GJGGHHHHGG.",
    ".JGHHHJJHHG.",
    "GJGHHJJHHHGH",
    "GJGHHJJJJHGH",
    "GGHHJJJJHHGH",
    "GGHHHHJHHHGH",
    ".GGHHJHHHGH.",
    ".HGGHHHHGGH.",
    "..HHGGGGHH..",
    "....IIII....",
};

constexpr char Cap[][15] = {
    ".....KKKK.....",
    "...KKAAKKKK...",
    "..KAANKLLLLK..",
    ".KAAKLLLLLLLK.",
    ".KKLLLLKNLLLK.",
    "KLLLKLKNLLLLLK",
    "LLLLLLLLLLLLLL",
    "MNNKNKNKNKNNNM",
    ".MMNKAAAANMMM.",
    ".....BAAB.....",
    ".....BAAB.....",
    "....BAAAAB....",
    "....CBBBBB....",
};

void sparkle(M5Canvas& cv, int x, int y, int size, uint32_t ink) {
    cv.fillRect(x - size, y - 1, size * 2, 3, ink);
    cv.fillRect(x - 1, y - size, 3, size * 2, ink);
}

// t 在 [0, duration] 上沿抛物线运动。
int arc(int t, int duration, int height) {
    return 4 * t * (duration - t) * height / (duration * duration);
}

void robot(M5Canvas& cv, int x, int y, int size, bool jumping, bool large) {
    pixels(cv, Bot, x, y, size, size);
    for (int side : {-1, 1}) {
        const int hand = x + side * size * 7 - size;
        const int level = y - (jumping ? 8 : 6) * size;
        cv.fillRect(hand, level, 2 * size, size * 3, 0xB6D8E8U);
        cv.fillRect(hand, level + (jumping ? -size : 2 * size), 2 * size, size, Gold);
    }
    if (large) {
        cv.fillRect(x - size, y - 18 * size, size * 2, size * 2, Violet);
        cv.fillRect(x - size, y - 6 * size, size * 2, size * 2, Violet);
    }
}
} // namespace

void RobotView::badge(M5Canvas& cv, Reward kind, int x, int y) {
    if (kind == Reward::Coin) pixels(cv, Medal, x, y + 12, 2, 2);
    else pixels(cv, Cap, x, y + 13, 2, 2);
}

void RobotView::draw(M5Canvas& cv, int last_x, int last_y, RewardFrame frame) {
    const int x = last_x + 62;
    const int floor = last_y - 2;
    cv.fillRect(last_x + 9, last_y - 1, 99, 3, COLOR_LINE);
    cv.fillRect(x - 39, last_y + 2, 78, 4, 0x116280U);

    constexpr int hit = 192;
    constexpr int flight = 2 * hit;
    const int t = frame.elapsed;
    const bool jumping = frame.kind != Reward::None && t < flight;
    const int lift = jumping ? arc(t, flight, 30) : 0;
    const int contact = floor - 18 * 3 - 30;
    if (jumping && t < hit) {
        // 小机器人头顶触碰能量片的那一帧，道具弹出。
        const auto color = frame.kind == Reward::Coin ? Gold : Violet;
        cv.fillRect(x - 16, contact - 7, 32, 7, color);
        cv.fillRect(x - 8, contact - 12, 16, 5, COLOR_TEXT);
    } else if (frame.kind == Reward::Coin) {
        const int age = t - hit;
        constexpr int duration = RewardTiming::CoinMs - hit;
        const int center = contact - 16 - arc(age, duration, 32);
        constexpr int spin[] = {3, 3, 2, 1, 2, 3};
        pixels(cv, Medal, x, center + 18, spin[(age / 48) % 6], 3);
        sparkle(cv, x - 30, center + age / 18 - 7, 5, Gold);
        sparkle(cv, x + 29, center + 12 - age / 30, 7, COLOR_TEXT);
    } else if (frame.kind == Reward::Mushroom && t < (int)RewardTiming::GrowMs) {
        const int age = t - hit;
        constexpr int duration = RewardTiming::GrowMs - hit;
        const int bottom = contact + 30 * age / duration - arc(age, duration, 37);
        pixels(cv, Cap, x, bottom, 3, 3);
        sparkle(cv, x - 32, bottom - 12, 5, Violet);
        sparkle(cv, x + 33, bottom - 27, 6, COLOR_TEXT);
    }
    const int grown_ms = t - (int)RewardTiming::GrowMs;
    const bool growing = frame.kind == Reward::Mushroom && frame.large;
    const int size = !frame.large ? 3 : growing && grown_ms < 96 ? 4 : 5;
    const int bounce = growing && grown_ms < 384 ? arc(grown_ms, 384, 13) : 0;
    robot(cv, x, floor - lift - bounce, size, jumping, frame.large);
    if (growing && grown_ms < 608) {
        const int y = floor - 81 - grown_ms / 12;
        sparkle(cv, x - 42, y, 6, Violet);
        sparkle(cv, x + 38, y - 14, 7, Gold);
        sparkle(cv, x - 16, y - 17, 4, COLOR_TEXT);
    }
}
