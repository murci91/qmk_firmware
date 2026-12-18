/* Copyright 2023 @ Keychron (https://keychron.com)
 * Custom NX, Auto-ESC & EEPROM Password Recorder for Keychron Q3 Pro SE ISO
 */

#include QMK_KEYBOARD_H
#include "report.h"
#include "host.h"
#include "eeconfig.h"

enum layers {
    MAC_BASE,
    MAC_FN,
    WIN_BASE,
    WIN_FN,
    _NX
};

enum custom_keycodes {
    PASS_REC = SAFE_RANGE, // Fn + M3: Grabar / Detener grabación en EEPROM
    PASS_PLAY              // M3: Reproducir contraseña guardada
};

// Variables para el bucle de ESC cada 20 segundos (M1 + M2)
static bool m1_held = false;
static bool m2_held = false;
static bool esc_loop_active = false;
static uint32_t esc_timer = 0;

// Variables para la grabación permanente en EEPROM (hasta 32 teclas con modificadores)
#define MAX_PASS_LEN 32
#define PASS_EEPROM_ADDR 900 // Dirección segura en EEPROM lejos de los datos de VIA/BT

typedef struct {
    uint16_t keycode;
    uint8_t mods;
} pass_step_t;

static bool is_recording_pass = false;
static uint8_t pass_len = 0;
static pass_step_t pass_buffer[MAX_PASS_LEN];

void save_pass_to_eeprom(void) {
    eeprom_update_byte((uint8_t *)PASS_EEPROM_ADDR, pass_len);
    eeprom_update_block(pass_buffer, (void *)(PASS_EEPROM_ADDR + 1), sizeof(pass_buffer));
}

void load_pass_from_eeprom(void) {
    uint8_t len = eeprom_read_byte((uint8_t *)PASS_EEPROM_ADDR);
    if (len <= MAX_PASS_LEN) {
        pass_len = len;
        eeprom_read_block(pass_buffer, (void *)(PASS_EEPROM_ADDR + 1), sizeof(pass_buffer));
    } else {
        pass_len = 0; // EEPROM virgen
    }
}

void play_pass_from_eeprom(void) {
    if (pass_len == 0 || pass_len > MAX_PASS_LEN) return;
    uint8_t saved_mods = get_mods();
    clear_mods();
    for (uint8_t i = 0; i < pass_len; i++) {
        uint8_t step_mods = pass_buffer[i].mods;
        if (step_mods) register_mods(step_mods);
        tap_code(pass_buffer[i].keycode);
        if (step_mods) unregister_mods(step_mods);
        wait_ms(12); // Pequeña pausa entre teclas para evitar pérdidas por Bluetooth
    }
    set_mods(saved_mods);
}

// Control de iluminación según el estado activo
void update_rgb_for_current_state(void) {
    if (is_recording_pass) {
        // Verde fijo mientras graba la contraseña (Hue 85, Sat 255, Val 255)
        rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
        rgb_matrix_sethsv_noeeprom(85, 255, 255);
    } else if (esc_loop_active) {
        // Naranja parpadeante mientras el bucle ESC está activo (Hue 20, Sat 255, Val 255)
        rgb_matrix_mode_noeeprom(RGB_MATRIX_BREATHING);
        rgb_matrix_sethsv_noeeprom(20, 255, 255);
    } else if (get_highest_layer(layer_state) == _NX) {
        // Azul Cyan sólido en Modo NX (Hue 128, Sat 255, Val 255)
        rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
        rgb_matrix_sethsv_noeeprom(128, 255, 255);
    } else {
        // Blanco reactivo por defecto al pulsar teclas (Hue 0, Sat 0, Val 255)
        rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_REACTIVE_SIMPLE);
        rgb_matrix_sethsv_noeeprom(0, 0, 255);
    }
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    // 1. Iniciar o detener grabación de contraseña (Fn + M3)
    if (keycode == PASS_REC) {
        if (record->event.pressed) {
            is_recording_pass = !is_recording_pass;
            if (is_recording_pass) {
                pass_len = 0;
            } else {
                save_pass_to_eeprom();
            }
            update_rgb_for_current_state();
        }
        return false;
    }

    // 2. Si está grabando, capturar pulsaciones (ignorando teclas de capa Fn o modificadores puros)
    if (is_recording_pass && record->event.pressed) {
        if (keycode >= QK_MOMENTARY && keycode <= QK_MOMENTARY_MAX) return true; // Permitir soltar/pulsar Fn
        if (keycode >= KC_LCTL && keycode <= KC_RGUI) return true; // Dejar que QMK registre Shift/AltGr en get_mods()
        if (pass_len < MAX_PASS_LEN) {
            pass_buffer[pass_len].keycode = keycode;
            pass_buffer[pass_len].mods = get_mods();
            pass_len++;
        }
        return true; // Sigue escribiendo normalmente mientras graba
    }

    // 3. Reproducir contraseña guardada (M3)
    if (keycode == PASS_PLAY) {
        if (record->event.pressed && !is_recording_pass) {
            play_pass_from_eeprom();
        }
        return false;
    }

    // 4. Detectar M1 (KC_F13) y M2 (KC_F14) pulsadas a la vez para bucle ESC
    if (keycode == KC_F13) {
        m1_held = record->event.pressed;
        if (m1_held && m2_held) {
            esc_loop_active = !esc_loop_active;
            if (esc_loop_active) {
                esc_timer = timer_read32();
                tap_code(KC_ESC);
            }
            update_rgb_for_current_state();
            return false;
        }
    } else if (keycode == KC_F14) {
        m2_held = record->event.pressed;
        if (m1_held && m2_held) {
            esc_loop_active = !esc_loop_active;
            if (esc_loop_active) {
                esc_timer = timer_read32();
                tap_code(KC_ESC);
            }
            update_rgb_for_current_state();
            return false;
        }
    }
    return true;
}

bool lpm_is_permitted(void) {
    return !esc_loop_active;
}

void matrix_scan_user(void) {
    if (esc_loop_active) {
        last_matrix_activity_trigger(); // Reinicia el contador de inactividad de Keychron (mantiene LEDs y BT activos)
        if (timer_elapsed32(esc_timer) >= 20000) {
            tap_code(KC_ESC);
            esc_timer = timer_read32();
        }
    }
}

void keyboard_post_init_user(void) {
    load_pass_from_eeprom(); // Carga la contraseña guardada al encender el teclado
    rgb_matrix_enable();
    rgb_matrix_mode(RGB_MATRIX_SOLID_REACTIVE_SIMPLE);
    rgb_matrix_sethsv(0, 0, 255);
}

layer_state_t layer_state_set_user(layer_state_t state) {
    if (!is_recording_pass && !esc_loop_active) {
        if (get_highest_layer(state) == _NX) {
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
            rgb_matrix_sethsv_noeeprom(128, 255, 255);
        } else {
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_REACTIVE_SIMPLE);
            rgb_matrix_sethsv_noeeprom(0, 0, 255);
        }
    }
    return state;
}

#define NX_ROTATE_STEP 35

void nx_mouse_rotate(int8_t x, int8_t y) {
    report_mouse_t report = {0};
    report.buttons = MOUSE_BTN3;
    host_mouse_send(&report);
    wait_ms(15);
    report.x = x;
    report.y = y;
    host_mouse_send(&report);
    wait_ms(15);
    report.buttons = 0;
    report.x = 0;
    report.y = 0;
    host_mouse_send(&report);
}

bool encoder_update_user(uint8_t index, bool clockwise) {
    uint8_t highest_layer = get_highest_layer(layer_state);
    if (highest_layer == MAC_FN || highest_layer == WIN_FN) {
        if (clockwise) {
            rgb_matrix_increase_val();
        } else {
            rgb_matrix_decrease_val();
        }
        return false;
    }
    if (highest_layer == _NX) {
        uint8_t mods = get_mods();
        if (mods & MOD_MASK_CTRL) {
            del_mods(MOD_MASK_CTRL);
            nx_mouse_rotate(0, clockwise ? -NX_ROTATE_STEP : NX_ROTATE_STEP);
            set_mods(mods);
        } else if (mods & MOD_MASK_SHIFT) {
            del_mods(MOD_MASK_SHIFT);
            tap_code16(clockwise ? LCTL(LALT(KC_RGHT)) : LCTL(LALT(KC_LEFT)));
            set_mods(mods);
        } else {
            nx_mouse_rotate(clockwise ? NX_ROTATE_STEP : -NX_ROTATE_STEP, 0);
        }
        return false;
    }
    if (clockwise) {
        tap_code(KC_VOLU);
    } else {
        tap_code(KC_VOLD);
    }
    return false;
}
// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [MAC_BASE] = LAYOUT_93_iso(
        KC_MUTE,   KC_ESC,             KC_BRID,  KC_BRIU,  KC_MCTL,  KC_LPAD,  RGB_VAD,  RGB_VAI,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,    KC_VOLU,  KC_SNAP,  KC_SIRI,  RGB_MOD,
                   KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,     KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,
        KC_F13,    KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,              KC_DEL,   KC_END,   KC_PGDN,
        KC_F14,    KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,  KC_NUHS,    KC_ENT,
        PASS_PLAY, KC_LSFT,  KC_NUBS,  KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,              KC_RSFT,            KC_UP,
        TG(_NX),   KC_LCTL,  KC_LOPT,  KC_LCMD,                                KC_SPC,                                 KC_RCMD,  KC_ROPT,  MO(MAC_FN), KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT),

    [MAC_FN] = LAYOUT_93_iso(
        RGB_TOG,   _______,            KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,     KC_F12,   _______,  _______,  RGB_TOG,
                   _______,  BT_HST1,  BT_HST2,  BT_HST3,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,   RGB_TOG,  RGB_MOD,  RGB_VAI,  RGB_HUI,  RGB_SAI,  RGB_SPI,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,   _______,  RGB_RMOD, RGB_VAD,  RGB_HUD,  RGB_SAD,  RGB_SPD,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        PASS_REC,  _______,  _______,  _______,  _______,  _______,  _______,  BAT_LVL,  NK_TOGG,  _______,  _______,  _______,  _______,              _______,            _______,
        _______,   _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),

    [WIN_BASE] = LAYOUT_93_iso(
        KC_MUTE,   KC_ESC,             KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,     KC_F12,   KC_PSCR,  KC_CTANA, RGB_MOD,
                   KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,     KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,
        KC_F13,    KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,              KC_DEL,   KC_END,   KC_PGDN,
        KC_F14,    KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,  KC_NUHS,    KC_ENT,
        PASS_PLAY, KC_LSFT,  KC_NUBS,  KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,              KC_RSFT,            KC_UP,
        TG(_NX),   KC_LCTL,  KC_LWIN,  KC_LALT,                                KC_SPC,                                 KC_RALT,  KC_RWIN,  MO(WIN_FN), KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT),

    [WIN_FN] = LAYOUT_93_iso(
        RGB_TOG,   _______,            KC_BRID,  KC_BRIU,  KC_TASK,  KC_FILE,  RGB_VAD,  RGB_VAI,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,  KC_VOLU,    _______,  _______,  RGB_TOG,
                   _______,  BT_HST1,  BT_HST2,  BT_HST3,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,   RGB_TOG,  RGB_MOD,  RGB_VAI,  RGB_HUI,  RGB_SAI,  RGB_SPI,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,   _______,  RGB_RMOD, RGB_VAD,  RGB_HUD,  RGB_SAD,  RGB_SPD,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        PASS_REC,  _______,  _______,  _______,  _______,  _______,  _______,  BAT_LVL,  NK_TOGG,  _______,  _______,  _______,  _______,              _______,            _______,
        _______,   _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),

    [_NX] = LAYOUT_93_iso(
        KC_BTN3,   _______,            _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
                   _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,            _______,
        TG(_NX),   _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),
};
