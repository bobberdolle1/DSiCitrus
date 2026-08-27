/*---------------------------------------------------------------------------------
    DSiCitrus - Nintendo DSi LCD De-Yellowing & Diagnostics Utility
    Native Nintendo DS/DSi Homebrew

    Copyright (C) 2026
    Based on GreenCitrus concepts for Nintendo 3DS.
    Licensed under MIT License.
---------------------------------------------------------------------------------*/

#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "version.h"

// Application information
#define APP_NAME        "DSiCitrus"
#define APP_VERSION     "v" DSICITRUS_VERSION_STRING
#define APP_SUBTITLE    "LCD de-yellowing utility for Nintendo DSi"

// States
typedef enum {
    STATE_MENU,
    STATE_COUNTDOWN,
    STATE_TREATMENT,
    STATE_COMPLETE,
    STATE_DIAGNOSTICS
} AppState;

// Screen selection
typedef enum {
    TARGET_BOTH = 0,
    TARGET_TOP = 1,
    TARGET_BOTTOM = 2
} ScreenTarget;

// Timer presets
typedef enum {
    PRESET_6H = 0,
    PRESET_12H,
    PRESET_24H,
    PRESET_48H,
    PRESET_UNLIMITED,
    PRESET_COUNT
} TimerPreset;

static const uint32_t PRESET_DURATIONS[PRESET_COUNT] = {
    6 * 3600,   // 6 hours
    12 * 3600,  // 12 hours
    24 * 3600,  // 24 hours (Default)
    48 * 3600,  // 48 hours
    0           // Unlimited
};

static const char* PRESET_LABELS[PRESET_COUNT] = {
    "6 hours",
    "12 hours",
    "24 hours (Default)",
    "48 hours",
    "Unlimited"
};

// Diagnostics patterns
typedef enum {
    DIAG_WHITE = 0,
    DIAG_BLACK,
    DIAG_RED,
    DIAG_GREEN,
    DIAG_BLUE,
    DIAG_GRAY50,
    DIAG_CYCLE,
    DIAG_COUNT
} DiagMode;

static const char* DIAG_NAMES[DIAG_COUNT] = {
    "1. Pure White (#FFFFFF)",
    "2. Pure Black (#000000)",
    "3. Pure Red   (#FF0000)",
    "4. Pure Green (#00FF00)",
    "5. Pure Blue  (#0000FF)",
    "6. 50% Gray   (#808080)",
    "7. RGB Color Cycle"
};

// Colors (15-bit RGB: 0..31 per component)
#define COLOR_WHITE   RGB15(31, 31, 31)
#define COLOR_BLACK   RGB15(0, 0, 0)
#define COLOR_RED     RGB15(31, 0, 0)
#define COLOR_GREEN   RGB15(0, 31, 0)
#define COLOR_BLUE    RGB15(0, 0, 31)
#define COLOR_GRAY50  RGB15(15, 15, 15)

// Global consoles
static PrintConsole topConsole;
static PrintConsole bottomConsole;

// State variables
static AppState currentState = STATE_MENU;
static ScreenTarget currentTarget = TARGET_BOTH;
static TimerPreset currentPreset = PRESET_24H; // Default: 24h

// Treatment runtime
static uint32_t treatmentSecondsElapsed = 0;
static uint32_t treatmentDurationTarget = 24 * 3600;
static uint32_t frameCounter = 0;
static int countdownSecondsRemaining = 5;
static int overlayFramesRemaining = 0;
static int startHoldFrames = 0;
#define START_HOLD_REQUIRED_FRAMES 120 // 2.0s at 60 FPS

// Diagnostics runtime
static DiagMode diagMode = DIAG_WHITE;
static bool diagAutoCycle = false;
static int diagCycleSpeed = 2; // 1 = slow, 2 = normal, 4 = fast
static int diagCyclePhase = 0; // 0..191
static bool diagShowOSD = true;
static int diagOSDFrames = 180; // 3 seconds initial OSD

// Helper: Format seconds to HH:MM:SS
static void formatTime(uint32_t totalSec, char* buffer, size_t size) {
    uint32_t h = totalSec / 3600;
    uint32_t m = (totalSec % 3600) / 60;
    uint32_t s = totalSec % 60;
    snprintf(buffer, size, "%02" PRIu32 ":%02" PRIu32 ":%02" PRIu32, h, m, s);
}

// Helper: Get battery and power status string
static void getBatteryInfoString(char* buffer, size_t size) {
    unsigned batt = pmGetBatteryState();
    bool charging = (batt & PM_BATT_CHARGING) != 0;
    unsigned level = PM_BATT_LEVEL(batt);

    int bars = (level * 4 + 7) / 15;
    if (bars > 4) bars = 4;
    if (bars < 0) bars = 0;

    char barStr[6];
    for (int i = 0; i < 4; i++) {
        barStr[i] = (i < bars) ? '=' : '-';
    }
    barStr[4] = '\0';

    snprintf(buffer, size, "[%s] %s", 
             barStr, 
             charging ? "AC Connected / Charging" : "On Battery");
}

// Compute smooth RGB15 color from 0..191 phase
static uint16_t computeCycleColor(int phase) {
    phase = phase % 192;
    int section = phase / 32;
    int step = phase % 32; // 0..31

    int r = 0, g = 0, b = 0;
    switch (section) {
        case 0: // Red -> Yellow (R=31, G 0..31, B=0)
            r = 31; g = step; b = 0; break;
        case 1: // Yellow -> Green (R 31..0, G=31, B=0)
            r = 31 - step; g = 31; b = 0; break;
        case 2: // Green -> Cyan (R=0, G=31, B 0..31)
            r = 0; g = 31; b = step; break;
        case 3: // Cyan -> Blue (R=0, G 31..0, B=31)
            r = 0; g = 31 - step; b = 31; break;
        case 4: // Blue -> Magenta (R 0..31, G=0, B=31)
            r = step; g = 0; b = 31; break;
        case 5: // Magenta -> Red (R=31, G=0, B 31..0)
            r = 31; g = 0; b = 31 - step; break;
    }
    return RGB15(r, g, b);
}

// Set solid backdrops on both engines
static void setBackdrops(uint16_t topColor, uint16_t bottomColor) {
    setBackdropColor(topColor);
    setBackdropColorSub(bottomColor);
}

// Show/hide consoles and enable/disable background layers
static void setConsolesVisible(bool visible) {
    if (visible) {
        videoSetMode(MODE_0_2D | DISPLAY_BG0_ACTIVE);
        videoSetModeSub(MODE_0_2D | DISPLAY_BG0_ACTIVE);
        bgShow(topConsole.bgId);
        bgShow(bottomConsole.bgId);
    } else {
        consoleSelect(&topConsole);
        consoleClear();
        consoleSelect(&bottomConsole);
        consoleClear();
        bgHide(topConsole.bgId);
        bgHide(bottomConsole.bgId);
        videoSetMode(MODE_0_2D);
        videoSetModeSub(MODE_0_2D);
    }
}

// Apply treatment screen colors
static void applyTreatmentColors(void) {
    switch (currentTarget) {
        case TARGET_BOTH:
            setBackdrops(COLOR_WHITE, COLOR_WHITE);
            break;
        case TARGET_TOP:
            setBackdrops(COLOR_WHITE, COLOR_BLACK);
            break;
        case TARGET_BOTTOM:
            setBackdrops(COLOR_BLACK, COLOR_WHITE);
            break;
    }
}

// Render Main Menu
static void renderMainMenu(void) {
    char battStr[64];
    getBatteryInfoString(battStr, sizeof(battStr));

    // Top Screen: Info, Branding, Instructions
    consoleSelect(&topConsole);
    consoleClear();
    iprintf("\x1b[1;33m================================\x1b[0m\n");
    iprintf("\x1b[1;32m      %s %s\x1b[0m\n", APP_NAME, APP_VERSION);
    iprintf("  %s\n", APP_SUBTITLE);
    iprintf("\x1b[1;33m================================\x1b[0m\n\n");

    iprintf("\x1b[1;37mSystem:\x1b[0m %s\n", isDSiMode() ? "Nintendo DSi" : "Nintendo DS/DSi");
    iprintf("\x1b[1;37mPower:\x1b[0m  %s\n\n", battStr);

    iprintf("\x1b[1;31mIMPORTANT ADVICE:\x1b[0m\n");
    iprintf("Set DSi brightness to \x1b[1;32mMAX\x1b[0m\n");
    iprintf("in System Settings before\n");
    iprintf("starting treatment!\n\n");
    iprintf("Keep console plugged into AC.\n");

    // Bottom Screen: Interactive Controls & Preset Selector
    consoleSelect(&bottomConsole);
    consoleClear();
    iprintf("\x1b[1;36m-------- START TREATMENT -------\x1b[0m\n");
    iprintf(" \x1b[1;32mA\x1b[0m     Both screens (#FFFFFF)\n");
    iprintf(" \x1b[1;32mX\x1b[0m     Top screen only\n");
    iprintf(" \x1b[1;32mB\x1b[0m     Bottom screen only\n");
    iprintf(" \x1b[1;32mY\x1b[0m     Diagnostics / LCD Test\n");
    iprintf(" \x1b[1;32mSTART\x1b[0m Exit to Loader\n\n");

    iprintf("\x1b[1;36m-------- TIMER PRESET ----------\x1b[0m\n");
    for (int i = 0; i < PRESET_COUNT; i++) {
        if (i == currentPreset) {
            iprintf(" \x1b[1;33m[*] %s\x1b[0m\n", PRESET_LABELS[i]);
        } else {
            iprintf(" [ ] %s\n", PRESET_LABELS[i]);
        }
    }
    iprintf("\n\x1b[37mUse \x1b[1;33mD-Pad UP/DOWN\x1b[0m\x1b[37m to change\x1b[0m\n");
}

// Render Countdown Screen (5 seconds initial preview)
static void renderCountdownScreen(void) {
    char targetName[32];
    switch (currentTarget) {
        case TARGET_BOTH:   strcpy(targetName, "Both Screens"); break;
        case TARGET_TOP:    strcpy(targetName, "Top Screen Only"); break;
        case TARGET_BOTTOM: strcpy(targetName, "Bottom Screen Only"); break;
    }

    consoleSelect(&topConsole);
    consoleClear();
    iprintf("\x1b[1;33m================================\x1b[0m\n");
    iprintf("\x1b[1;32m     STARTING TREATMENT         \x1b[0m\n");
    iprintf("\x1b[1;33m================================\x1b[0m\n\n");
    iprintf("\x1b[1;37mTarget LCD:\x1b[0m   %s\n", targetName);
    iprintf("\x1b[1;37mDuration:\x1b[0m     %s\n\n", PRESET_LABELS[currentPreset]);
    iprintf("\x1b[1;32mStarting in %d seconds...\x1b[0m\n\n", countdownSecondsRemaining);
    iprintf("All UI will hide automatically\n");
    iprintf("for true uniform #FFFFFF display.\n");

    consoleSelect(&bottomConsole);
    consoleClear();
    iprintf("\x1b[1;36m------- TREATMENT CONTROLS -----\x1b[0m\n\n");
    iprintf(" \x1b[1;33mSELECT\x1b[0m\n");
    iprintf("   Temporary status overlay (5s)\n\n");
    iprintf(" \x1b[1;33mHold START (2s)\x1b[0m\n");
    iprintf("   Stop treatment / return menu\n\n");
    iprintf(" \x1b[1;33mL+R+START+SELECT\x1b[0m\n");
    iprintf("   Emergency reset\n\n");
    iprintf(" \x1b[1;33mPower Button\x1b[0m\n");
    iprintf("   Tap = Exit, Hold = Power Off\n");
}

// Render Status Overlay during Treatment
static void renderStatusOverlay(void) {
    char elapsedStr[32], remainStr[32], battStr[64];
    formatTime(treatmentSecondsElapsed, elapsedStr, sizeof(elapsedStr));

    if (treatmentDurationTarget > 0) {
        uint32_t rem = (treatmentSecondsElapsed < treatmentDurationTarget) ? 
                       (treatmentDurationTarget - treatmentSecondsElapsed) : 0;
        formatTime(rem, remainStr, sizeof(remainStr));
    } else {
        strcpy(remainStr, "Unlimited");
    }

    getBatteryInfoString(battStr, sizeof(battStr));

    const char* modeStr = (currentTarget == TARGET_BOTH) ? "Both Screens" :
                          ((currentTarget == TARGET_TOP) ? "Top Screen" : "Bottom Screen");

    // Display overlay on Bottom Screen (or Top Screen if bottom is white only)
    PrintConsole* targetCons = (currentTarget == TARGET_BOTTOM) ? &topConsole : &bottomConsole;
    consoleSelect(targetCons);
    consoleClear();

    iprintf("\x1b[1;33m================================\x1b[0m\n");
    iprintf("\x1b[1;32m      TREATMENT IN PROGRESS     \x1b[0m\n");
    iprintf("\x1b[1;33m================================\x1b[0m\n\n");
    iprintf("\x1b[1;37mTarget:\x1b[0m    %s (#FFFFFF)\n", modeStr);
    iprintf("\x1b[1;37mElapsed:\x1b[0m   %s\n", elapsedStr);
    iprintf("\x1b[1;37mRemaining:\x1b[0m %s\n", remainStr);
    iprintf("\x1b[1;37mPower:\x1b[0m     %s\n\n", battStr);

    if (startHoldFrames > 0) {
        int progress = (startHoldFrames * 10) / START_HOLD_REQUIRED_FRAMES;
        char bar[12];
        for (int i = 0; i < 10; i++) bar[i] = (i < progress) ? '>' : ' ';
        bar[10] = '\0';
        iprintf("\x1b[1;31mCanceling... [%s]\x1b[0m\n", bar);
    } else {
        iprintf("\x1b[37mHold \x1b[1;33mSTART (2s)\x1b[0m\x1b[37m to stop\x1b[0m\n");
        iprintf("\x1b[37mOverlay hides in %ds\x1b[0m\n", (overlayFramesRemaining / 60) + 1);
    }
}

// Render Completion Screen
static void renderCompletionScreen(void) {
    char elapsedStr[32];
    formatTime(treatmentSecondsElapsed, elapsedStr, sizeof(elapsedStr));

    consoleSelect(&topConsole);
    consoleClear();
    iprintf("\x1b[1;32m================================\x1b[0m\n");
    iprintf("\x1b[1;32m      TREATMENT COMPLETE!       \x1b[0m\n");
    iprintf("\x1b[1;32m================================\x1b[0m\n\n");
    iprintf("Total treatment time:\n");
    iprintf("\x1b[1;33m  %s\x1b[0m\n\n", elapsedStr);
    iprintf("Both LCDs are now in safe black\n");
    iprintf("state to prevent further wear.\n\n");
    iprintf("Power was kept on safely.\n");

    consoleSelect(&bottomConsole);
    consoleClear();
    iprintf("\x1b[1;36m--------------------------------\x1b[0m\n");
    iprintf("Inspect your DSi screens for\n");
    iprintf("reduced yellowing!\n\n");
    iprintf("If yellowing persists, you can\n");
    iprintf("run another session.\n\n");
    iprintf("Press \x1b[1;33mSTART\x1b[0m or \x1b[1;32mA\x1b[0m to return\n");
    iprintf("to the Main Menu.\n");
    iprintf("\x1b[1;36m--------------------------------\x1b[0m\n");
}

// Render Diagnostics OSD
static void renderDiagnosticsOSD(void) {
    if (!diagShowOSD) {
        consoleSelect(&bottomConsole);
        consoleClear();
        return;
    }

    consoleSelect(&bottomConsole);
    consoleClear();
    iprintf("\x1b[1;36m======= LCD DIAGNOSTICS ========\x1b[0m\n");
    iprintf("Current: \x1b[1;33m%s\x1b[0m\n\n", DIAG_NAMES[diagMode]);
    iprintf("Controls:\n");
    iprintf(" \x1b[1;32mD-Pad L/R\x1b[0m  Change pattern\n");
    iprintf(" \x1b[1;32mA\x1b[0m          Toggle Auto-Cycle: %s\n", diagAutoCycle ? "\x1b[1;32mON\x1b[0m" : "OFF");
    iprintf(" \x1b[1;32mD-Pad U/D\x1b[0m  Cycle speed: %dx\n", diagCycleSpeed);
    iprintf(" \x1b[1;32mSELECT\x1b[0m     Toggle this OSD\n");
    iprintf(" \x1b[1;32mSTART\x1b[0m      Return to Main Menu\n");
    iprintf("\x1b[1;36m================================\x1b[0m\n");
    iprintf("Use to check yellowing, stuck\n");
    iprintf("pixels, and color uniformity.\n");
}

// Apply diagnostics color pattern
static void applyDiagnosticsPattern(void) {
    uint16_t color = COLOR_WHITE;
    switch (diagMode) {
        case DIAG_WHITE:   color = COLOR_WHITE; break;
        case DIAG_BLACK:   color = COLOR_BLACK; break;
        case DIAG_RED:     color = COLOR_RED; break;
        case DIAG_GREEN:   color = COLOR_GREEN; break;
        case DIAG_BLUE:    color = COLOR_BLUE; break;
        case DIAG_GRAY50:  color = COLOR_GRAY50; break;
        case DIAG_CYCLE:   color = computeCycleColor(diagCyclePhase); break;
        default:           color = COLOR_WHITE; break;
    }
    setBackdrops(color, color);
}

// Main entry point
int main(void) {
    // 1. Initialize video memory and 2D engines
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);

    // Set video modes with BG0 active for text console
    videoSetMode(MODE_0_2D | DISPLAY_BG0_ACTIVE);
    videoSetModeSub(MODE_0_2D | DISPLAY_BG0_ACTIVE);

    // Main engine on Top LCD
    lcdMainOnTop();

    // 2. Initialize consoles on both displays
    consoleInit(&topConsole, 0, BgType_Text4bpp, BgSize_T_256x256, 31, 0, true, true);
    consoleInit(&bottomConsole, 0, BgType_Text4bpp, BgSize_T_256x256, 31, 0, false, true);

    // Initial backdrop color: black
    setBackdrops(COLOR_BLACK, COLOR_BLACK);
    setConsolesVisible(true);

    renderMainMenu();

    // 3. Main Power-Managed Loop
    while (pmMainLoop()) {
        threadWaitForVBlank();
        scanKeys();

        uint32_t kDown = keysDown();
        uint32_t kHeld = keysHeld();

        frameCounter++;

        // -------------------------------------------------------------
        // STATE: MAIN MENU
        // -------------------------------------------------------------
        if (currentState == STATE_MENU) {
            bool updateMenu = false;

            // Timer Preset Selection (UP / DOWN)
            if (kDown & KEY_UP) {
                if (currentPreset > 0) {
                    currentPreset = (TimerPreset)(currentPreset - 1);
                    updateMenu = true;
                }
            } else if (kDown & KEY_DOWN) {
                if (currentPreset < PRESET_COUNT - 1) {
                    currentPreset = (TimerPreset)(currentPreset + 1);
                    updateMenu = true;
                }
            }

            // Start Treatments
            if (kDown & KEY_A) { // Both Screens
                currentTarget = TARGET_BOTH;
                currentState = STATE_COUNTDOWN;
                countdownSecondsRemaining = 5;
                frameCounter = 0;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderCountdownScreen();
            } else if (kDown & KEY_X) { // Top Screen
                currentTarget = TARGET_TOP;
                currentState = STATE_COUNTDOWN;
                countdownSecondsRemaining = 5;
                frameCounter = 0;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderCountdownScreen();
            } else if (kDown & KEY_B) { // Bottom Screen
                currentTarget = TARGET_BOTTOM;
                currentState = STATE_COUNTDOWN;
                countdownSecondsRemaining = 5;
                frameCounter = 0;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderCountdownScreen();
            } else if (kDown & KEY_Y) { // Diagnostics Mode
                currentState = STATE_DIAGNOSTICS;
                diagMode = DIAG_WHITE;
                diagAutoCycle = false;
                diagShowOSD = true;
                diagOSDFrames = 180;
                setConsolesVisible(true);
                consoleSelect(&topConsole);
                consoleClear();
                bgHide(topConsole.bgId); // Top screen shows pure pattern
                applyDiagnosticsPattern();
                renderDiagnosticsOSD();
            } else if (kDown & KEY_START) { // Exit to Loader
                break;
            }

            // Periodic status update (battery / power)
            if (updateMenu || (frameCounter % 60 == 0)) {
                renderMainMenu();
            }
        }

        // -------------------------------------------------------------
        // STATE: TREATMENT COUNTDOWN (5 seconds)
        // -------------------------------------------------------------
        else if (currentState == STATE_COUNTDOWN) {
            // Cancel countdown if START pressed
            if (kDown & KEY_START) {
                currentState = STATE_MENU;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderMainMenu();
                continue;
            }

            if (frameCounter % 60 == 0) {
                countdownSecondsRemaining--;
                if (countdownSecondsRemaining <= 0) {
                    // Start Treatment Mode!
                    currentState = STATE_TREATMENT;
                    treatmentSecondsElapsed = 0;
                    treatmentDurationTarget = PRESET_DURATIONS[currentPreset];
                    overlayFramesRemaining = 0;
                    startHoldFrames = 0;
                    frameCounter = 0;

                    // Hide all UI completely for 100% pure hardware color
                    setConsolesVisible(false);
                    applyTreatmentColors();
                } else {
                    renderCountdownScreen();
                }
            }
        }

        // -------------------------------------------------------------
        // STATE: TREATMENT RUNNING
        // -------------------------------------------------------------
        else if (currentState == STATE_TREATMENT) {
            // Timekeeping (60 frames per second)
            if (frameCounter % 60 == 0) {
                treatmentSecondsElapsed++;

                // Check timer expiration
                if (treatmentDurationTarget > 0 && treatmentSecondsElapsed >= treatmentDurationTarget) {
                    currentState = STATE_COMPLETE;
                    setBackdrops(COLOR_BLACK, COLOR_BLACK);
                    setConsolesVisible(true);
                    renderCompletionScreen();
                    continue;
                }
            }

            // SELECT button toggles/refreshes 5-second status overlay
            if (kDown & KEY_SELECT) {
                overlayFramesRemaining = 300; // 5 seconds at 60 FPS
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderStatusOverlay();
            }

            // Monitor START hold for cancellation (2 seconds)
            if (kHeld & KEY_START) {
                startHoldFrames++;
                if (startHoldFrames >= START_HOLD_REQUIRED_FRAMES) {
                    // Cancel treatment and return to Menu
                    currentState = STATE_MENU;
                    setBackdrops(COLOR_BLACK, COLOR_BLACK);
                    setConsolesVisible(true);
                    renderMainMenu();
                    continue;
                }
                // Show cancellation progress
                if (overlayFramesRemaining < 60) {
                    overlayFramesRemaining = 60;
                }
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderStatusOverlay();
            } else {
                startHoldFrames = 0;
            }

            // Handle Overlay Timer
            if (overlayFramesRemaining > 0) {
                overlayFramesRemaining--;
                if (overlayFramesRemaining == 0) {
                    // Hide overlay again - pure white/black restored!
                    setConsolesVisible(false);
                    applyTreatmentColors();
                } else if (frameCounter % 30 == 0) {
                    renderStatusOverlay();
                }
            }
        }

        // -------------------------------------------------------------
        // STATE: TREATMENT COMPLETE
        // -------------------------------------------------------------
        else if (currentState == STATE_COMPLETE) {
            if ((kDown & KEY_START) || (kDown & KEY_A) || (kDown & KEY_B)) {
                currentState = STATE_MENU;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderMainMenu();
            }
        }

        // -------------------------------------------------------------
        // STATE: DIAGNOSTICS / LCD TEST
        // -------------------------------------------------------------
        else if (currentState == STATE_DIAGNOSTICS) {
            bool updateDiag = false;

            // Pattern Navigation
            if (kDown & KEY_LEFT) {
                diagMode = (DiagMode)((diagMode + DIAG_COUNT - 1) % DIAG_COUNT);
                updateDiag = true;
            } else if (kDown & KEY_RIGHT) {
                diagMode = (DiagMode)((diagMode + 1) % DIAG_COUNT);
                updateDiag = true;
            }

            // Toggle Auto RGB Cycle
            if (kDown & KEY_A) {
                diagAutoCycle = (diagAutoCycle ? false : true);
                if (diagAutoCycle) diagMode = DIAG_CYCLE;
                updateDiag = true;
            }

            // Adjust Cycle Speed
            if (kDown & KEY_UP) {
                if (diagCycleSpeed < 8) diagCycleSpeed *= 2;
                updateDiag = true;
            } else if (kDown & KEY_DOWN) {
                if (diagCycleSpeed > 1) diagCycleSpeed /= 2;
                updateDiag = true;
            }

            // Toggle OSD
            if (kDown & KEY_SELECT) {
                diagShowOSD = (diagShowOSD ? false : true);
                if (diagShowOSD) {
                    videoSetModeSub(MODE_0_2D | DISPLAY_BG0_ACTIVE);
                    bgShow(bottomConsole.bgId);
                    diagOSDFrames = 300;
                } else {
                    bgHide(bottomConsole.bgId);
                    videoSetModeSub(MODE_0_2D);
                    diagOSDFrames = 0;
                }
                updateDiag = true;
            }

            // Exit Diagnostics to Menu
            if (kDown & KEY_START) {
                currentState = STATE_MENU;
                setBackdrops(COLOR_BLACK, COLOR_BLACK);
                setConsolesVisible(true);
                renderMainMenu();
                continue;
            }

            // Auto cycle phase progression
            if (diagMode == DIAG_CYCLE || diagAutoCycle) {
                diagCyclePhase = (diagCyclePhase + diagCycleSpeed) % 192;
                applyDiagnosticsPattern();
            } else if (updateDiag) {
                applyDiagnosticsPattern();
            }

            // OSD timeout (if active)
            if (diagOSDFrames > 0) {
                diagOSDFrames--;
                if (diagOSDFrames == 0 && diagShowOSD) {
                    diagShowOSD = false;
                    bgHide(bottomConsole.bgId);
                    videoSetModeSub(MODE_0_2D);
                }
            }

            if (updateDiag && diagShowOSD) {
                renderDiagnosticsOSD();
            }
        }
    }

    // 4. Clean exit back to loader
    setBackdrops(COLOR_BLACK, COLOR_BLACK);
    return 0;
}
