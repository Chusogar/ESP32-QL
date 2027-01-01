/*
	Author: bitluni 2019
	License:
	Creative Commons Attribution ShareAlike 4.0
	https://creativecommons.org/licenses/by-sa/4.0/

	For further details check out:
		https://youtube.com/bitlunislab
		https://github.com/bitluni
		http://bitluni.net
*/
#pragma once

#include "../I2S/I2S.h"

enum vmodeproperties {
	hFront,	hSync, hBack, hRes,	vFront,	vSync, vBack, vRes,	vDiv, hSyncPolarity, vSyncPolarity,	r1sdm0,	r1sdm1,	r1sdm2,	r1odiv,	r0sdm2,	r0odiv
};

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ESP32-QL: the QL's 512 x 256 in the VESA 1024 x 768 @ 60 Hz timing with its pixels twice as wide (32.5 MHz) and each of
// its lines three times (768 / 3 = 256): every monitor takes it, and the QL's picture fills the screen (4:3).
// APLL: f = 40 MHz x (4 + sdm2 + sdm1 / 256 + sdm0 / 65536) / (2 x (odiv + 2)) = 2 x the pixel clock, the VCO (40 MHz x (4 + ...))
// within 350-500 MHz: rev. 1 and later 65 MHz exactly (VCO 390 MHz: 9.75, odiv 1); rev. 0 (no fractional part) 65 MHz with
// the VCO at 520 MHz (13, odiv 2), a little over its range.
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#define VgaMode_QL_512x256           { 12, 68, 80, 512, 3, 6, 29, 768, 3, 1, 1, 0,192,5,1, 9,2 } // 48363 Hz / 60.0 Hz
#define VgaMode_QL_512x256_scanlines { 12, 68, 80, 512, 3, 6, 29, 768, 3, 1, 1, 0,192,5,1, 9,2 } // the same, every 3rd line black

#define VMODE_QL            0
#define VMODE_QL_SCANLINES  1

const unsigned short int vidmodes[2][17]={
	VgaMode_QL_512x256, VgaMode_QL_512x256_scanlines
};

class VGA : public I2S {

  public:

	VGA(const int i2sIndex = 0);

	bool init(int mode, const int *pinMap, const int bitCount, const int clockPin = -1);

	int mode;

	int CenterH = 0;
	int CenterV = 0;

  protected:

	virtual void initSyncBits() = 0;
	virtual long syncBits(bool h, bool v) = 0;

	long vsyncBit;
	long hsyncBit;
	long vsyncBitI;
	long hsyncBitI;

	virtual void allocateLineBuffers();
	virtual void allocateLineBuffers(void **frameBuffer);
	virtual void propagateResolution(const int xres, const int yres) = 0;

};
