// ESP32-QL PC port: bitluni's VGA6Bit without the VGA: the same framebuffer
// (one pointer a line, the DMA's byte order, R2 G2 B2 and the sync bits),
// drawn by the ESP32Lib's graphics (src/ESP32Lib/Graphics, CC BY-SA 4.0)
// and shown in the PC's window (pc_main.cpp)
#pragma once
#include <stdlib.h>
#include <string.h>
#include "ESP32Lib/Graphics/GraphicsR2G2B2S2Swapped.h"

enum vmodeproperties {
    hFront, hSync, hBack, hRes, vFront, vSync, vBack, vRes, vDiv, hSyncPolarity, vSyncPolarity, r1sdm0, r1sdm1, r1sdm2, r1odiv, r0sdm2, r0odiv
};

#define VgaMode_QL_512x256           { 12, 68, 80, 512, 3, 6, 29, 768, 3, 1, 1, 0,192,5,1, 9,2 }
#define VgaMode_QL_512x256_scanlines { 12, 68, 80, 512, 3, 6, 29, 768, 3, 1, 1, 0,192,5,1, 9,2 }

#define VMODE_QL            0
#define VMODE_QL_SCANLINES  1

const unsigned short int vidmodes[2][17] = {
    VgaMode_QL_512x256, VgaMode_QL_512x256_scanlines
};

class VGA6Bit : public GraphicsR2G2B2S2Swapped
{
  public:

    int mode = 0;
    int CenterH = 0;
    int CenterV = 0;
    bool VGA6Bit_useinterrupt = false;

    bool init(int mode, const int *redPins, const int *greenPins, const int *bluePins, const int hsyncPin, const int vsyncPin, const int clockPin = -1) {
        (void)redPins; (void)greenPins; (void)bluePins; (void)hsyncPin; (void)vsyncPin; (void)clockPin;
        this->mode = mode;
        SBits = 0xc0;               // both syncs inactive (the modes' negative polarity)
        setResolution(vidmodes[mode][hRes], vidmodes[mode][vRes] / vidmodes[mode][vDiv]);
        return true;
    }

    virtual Color **allocateFrameBuffer() {
        Color **fb = (Color **)malloc(yres * sizeof(Color *));
        for (int y = 0; y < yres; y++) {
            fb[y] = (Color *)malloc(xres);
            memset(fb[y], SBits, xres);
        }
        return fb;
    }

    static void interrupt(void *arg);

};
