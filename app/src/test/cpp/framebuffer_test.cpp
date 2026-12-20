#include "framebuffer.h"
#include <array>
#include <cassert>
#include <limits>
using namespace cyber3ds;
int main() {
    Framebuffer fb;
    std::array<std::uint8_t, 24> bytes{};
    bytes.fill(0xAA);
    std::uint32_t pixel = 0;
    assert(!fb.getPixel(0, 0, pixel));
    assert(!fb.bind(bytes.data(), bytes.size(), 0, 2, 12));
    assert(!fb.bind(bytes.data(), bytes.size(), 2, 2, 7));
    assert(!fb.bind(bytes.data(), 23, 2, 2, 12));
    assert(!fb.bind(bytes.data(), bytes.size(), std::numeric_limits<std::size_t>::max(), 2, 12));
    assert(fb.bind(bytes.data(), bytes.size(), 2, 2, 12));
    assert(fb.setPixel(1, 1, 0x12345678U));
    assert(fb.getPixel(1, 1, pixel) && pixel == 0x12345678U);
    assert(bytes[16] == 0x12 && bytes[19] == 0x78);
    assert(!fb.setPixel(2, 0, 0) && !fb.getPixel(0, 2, pixel));
    fb.clear();
    assert(fb.getPixel(1, 1, pixel) && pixel == 0);
    assert(bytes[8] == 0xAA && bytes[20] == 0xAA);
    fb.fillRect(1, 0, std::numeric_limits<std::size_t>::max(), 2, 0xABCDEF01U);
    assert(fb.getPixel(1, 0, pixel) && pixel == 0xABCDEF01U);
    assert(fb.getPixel(1, 1, pixel) && pixel == 0xABCDEF01U);
    assert(fb.getPixel(0, 0, pixel) && pixel == 0);
    assert(bytes[8] == 0xAA && bytes[20] == 0xAA);
    fb.fillRect(2, 0, 1, 1, 0xFFFFFFFFU);
    fb.fillRect(0, 0, 0, 2, 0xFFFFFFFFU);
    assert(fb.getPixel(0, 0, pixel) && pixel == 0);
    fb.drawHorizontalLine(0, 1, 2, 0x11223344U);
    assert(fb.getPixel(0, 1, pixel) && pixel == 0x11223344U);
    assert(fb.getPixel(1, 1, pixel) && pixel == 0x11223344U);
    fb.drawHorizontalLine(1, 0, std::numeric_limits<std::size_t>::max(), 0x55667788U);
    assert(fb.getPixel(1, 0, pixel) && pixel == 0x55667788U);
    fb.drawHorizontalLine(0, 2, 1, 0xFFFFFFFFU);
    fb.drawHorizontalLine(0, 0, 0, 0xFFFFFFFFU);
    assert(fb.getPixel(0, 0, pixel) && pixel == 0);
    assert(bytes[8] == 0xAA && bytes[20] == 0xAA);
    fb.drawVerticalLine(0, 0, 2, 0x10203040U);
    assert(fb.getPixel(0, 0, pixel) && pixel == 0x10203040U);
    assert(fb.getPixel(0, 1, pixel) && pixel == 0x10203040U);
    fb.drawVerticalLine(1, 1, std::numeric_limits<std::size_t>::max(), 0xAABBCCDDU);
    assert(fb.getPixel(1, 1, pixel) && pixel == 0xAABBCCDDU);
    fb.drawVerticalLine(2, 0, 1, 0xFFFFFFFFU);
    fb.drawVerticalLine(0, 0, 0, 0xFFFFFFFFU);
    assert(fb.getPixel(0, 0, pixel) && pixel == 0x10203040U);
    assert(bytes[8] == 0xAA && bytes[20] == 0xAA);
    std::array<std::uint8_t, 16> image{{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}};
    assert(!fb.blit(nullptr, 16, 2, 2, 8, 0, 0));
    assert(!fb.blit(image.data(), 15, 2, 2, 8, 0, 0));
    assert(fb.blit(image.data(), image.size(), 2, 2, 8, 1, 0));
    assert(fb.getPixel(1, 0, pixel) && pixel == 0x01020304U);
    assert(fb.getPixel(1, 1, pixel) && pixel == 0x090A0B0CU);
    assert(bytes[8] == 0xAA && bytes[20] == 0xAA);
    assert(fb.blit(image.data(), image.size(), 2, 2, 8, 2, 2));
}
