/*
 * app_klicker.cpp — simple tally counter
 *
 * Portrait 368×448, canvas.
 *
 * Controls:
 *   BOOT short press – decrement count
 *   BOOT long press  – reset to zero
 *   PWR  short press – increment count
 */

#include "app_klicker.h"
#include "app_common.h"
#include <Arduino.h>
#include "canvas/Arduino_Canvas.h"
#include "pin_config.h"
#include "HWCDC.h"

extern USBCDC USBSerial;
extern Arduino_Canvas *g_canvas;

#define BOOT_BTN    0
#define PWR_POLL_MS 50

static Arduino_Canvas  *canvas    = nullptr;
static long             s_count   = 0;
static bool             s_bootWas = false;
static uint32_t         s_bootDownAt = 0;   // millis when BOOT went LOW; 0 = not held
static bool             s_resetFired = false;
static uint32_t         s_lastPwr = 0;
#define BOOT_LONG_MS 800

static void draw() {
    canvas->fillScreen(0x0000);

    int16_t cx = LCD_WIDTH / 2;
    int16_t cy = LCD_HEIGHT / 2 - 20;

    // Subtle panel behind count
    canvas->fillRoundRect(cx - 150, cy - 70, 300, 140, 16, 0x1082);

    char buf[14];
    ltoa(s_count, buf, 10);
    int n = strlen(buf);

    // Scale text to fit inside panel — pixelated hero form (hero rule)
    uint8_t sx, sy, mg;
    if      (n <= 3) { sx = 9; sy = 10; mg = 2; }
    else if (n <= 5) { sx = 6; sy = 7;  mg = 2; }
    else if (n <= 7) { sx = 4; sy = 5;  mg = 1; }
    else             { sx = 3; sy = 4;  mg = 1; }
    int16_t cw = sx * 6 + mg;
    int16_t ch = sy * 8;
    canvas->setTextSize(sx, sy, mg);
    canvas->setTextColor(0xFFFF);
    canvas->setCursor((LCD_WIDTH - n * cw) / 2, cy - ch / 2);
    canvas->print(buf);

    // Label above panel — bumped from size 1 (HUD-only) to size 2
    canvas->setTextSize(2);
    canvas->setTextColor(0x4208);
    const char *label = "KLICKER";
    canvas->setCursor((LCD_WIDTH - (int16_t)(strlen(label) * 12)) / 2, cy - 100);
    canvas->print(label);

    // Pill labels anchored to hardware buttons
    // BOOT (button 0) = long-press reset; PWR (button 1) = +1
    draw_pill_label(canvas, 0, 0, "-1");
    draw_pill_label(canvas, 0, 1, "+1");

    draw_battery_g(canvas, LCD_WIDTH, LCD_HEIGHT);
    draw_watermark_g(canvas, LCD_WIDTH, LCD_HEIGHT);
    canvas->flush();
}

void app_klicker_setup(Arduino_SH8601 *gfx) {
    (void)gfx;
    canvas    = g_canvas;
    s_count   = 0;
    s_bootWas = false;
    s_lastPwr = 0;
    pinMode(BOOT_BTN, INPUT_PULLUP);
    draw();
}

void app_klicker_loop() {
    common_tick();
    uint32_t now = millis();

    // BOOT — long press resets to zero. Short press is intentionally a no-op.
    bool boot = (digitalRead(BOOT_BTN) == LOW);
    if (boot && !s_bootWas) {
        s_bootDownAt = now;
        s_resetFired = false;
    }
    if (boot && !s_resetFired && (now - s_bootDownAt) >= BOOT_LONG_MS) {
        common_activity();
        s_count = 0;
        s_resetFired = true;
        draw();
    }
    if (!boot && s_bootWas) {
        // Released — short press = decrement (only if reset didn't fire)
        if (!s_resetFired && s_bootDownAt != 0 && (now - s_bootDownAt) < BOOT_LONG_MS) {
            common_activity();
            s_count--;
            draw();
        }
        s_bootDownAt = 0;
    }
    s_bootWas = boot;

    // PWR — short press increments
    if (common_consume_pwr_short()) {
        common_activity();
        s_count++;
        draw();
    }

    delay(10);
}
