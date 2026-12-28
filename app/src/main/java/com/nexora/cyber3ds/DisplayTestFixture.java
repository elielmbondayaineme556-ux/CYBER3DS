package com.nexora.cyber3ds;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Synthetic 3DSX fixture for the prototype display service, not a real game. */
final class DisplayTestFixture {
    private DisplayTestFixture() {}

    static byte[] build() {
        int base = 0x00100000;
        int[] words = {
            0xE59F0018, 0xE59F1018, 0xE3A02018, 0xEF00002A,
            0xE59F1010, 0xEF00002A, 0xEF000003, 0xE1A00000,
            base + 44, base + 56, base + 80
        };
        int codeSize = 104;
        ByteBuffer b = ByteBuffer.allocate(32 + 24 + codeSize).order(ByteOrder.LITTLE_ENDIAN);
        b.put(new byte[]{'3','D','S','X'}).putShort((short)32).putShort((short)8);
        b.putInt(0).putInt(0).putInt(codeSize).putInt(0).putInt(0).putInt(0);
        b.position(56);
        for (int word : words) b.putInt(word);
        b.put(new byte[]{'d','i','s','p',':','s','i','m',0});
        b.position(56 + 56);
        putRect(b, 0, 20, 20, 160, 80, 0x39A8FFFF);
        putRect(b, 1, 30, 30, 120, 70, 0x36B888FF);
        return b.array();
    }

    private static void putRect(ByteBuffer b, int screen, int x, int y, int w, int h, int rgba) {
        b.putInt(screen).putInt(x).putInt(y).putInt(w).putInt(h).putInt(rgba);
    }
}
