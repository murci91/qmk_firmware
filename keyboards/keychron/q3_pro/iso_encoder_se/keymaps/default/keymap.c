/* Copyright 2023 @ Keychron (https://keychron.com)
 * Custom NX & ESC Loop Firmware for Keychron Q3 Pro SE ISO
 */

#include QMK_KEYBOARD_H
#include "report.h"
#include "host.h"

enum layers {
    MAC_BASE,
    MAC_FN,
    WIN_BASE,
    WIN_FN,
    _NX
};

// Variables para el bucle de ESC cada 20 segundos
static bool esc_loop_active = false;
static uint32_t esc_timer = 0;

// Definición del Combo M1 (KC_F13) + M2 (KC_F14)
enum combos {
    M1_M2_ESC_LOOP
};

const uint16_t PROGMEM m1_m2_combo[] = {KC_F13, KC_F14, COMBO_END};

combo_t key_combos[] = {
    [M1_M2_ESC_LOOP] = COMBO_ACTION(m1_m2_combo),
};

void process_combo_event(uint16_t combo_index, bool pressed) {
    if (combo_index == M1_M2_ESC_LOOP && pressed) {
        esc_loop_active = !esc_loop_active;
        if (esc_loop_active) {
            esc_timer = timer_read32();
            tap_code(KC_ESC); // Manda el primer ESC al instante
        }
    }
}

void matrix_scan_user(void) {
    if (esc_loop_active && timer_elapsed32(esc_timer) >= 20000) {
        tap_code(KC_ESC);
        esc_timer = timer_read32();
    }
}

// Iluminación por defecto al encender: reactiva en BLANCO al pulsar teclas
void keyboard_post_init_user(void) {
    rgb_matrix_enable_noeeprom();
    rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_REACTIVE_SIMPLE);
    rgb_matrix_sethsv_noeeprom(0, 0, 255); // Blanco puro (Hue 0, Sat 0, Val 255)
}

// Cambio de modo RGB al entrar/salir de Modo NX (M4)
layer_state_t layer_state_set_user(layer_state_t state) {
    if (get_highest_layer(state) == _NX) {
        rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
        rgb_matrix_sethsv_noeeprom(128, 255, 255);
    } else {
        rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_REACTIVE_SIMPLE);
        rgb_matrix_sethsv_noeeprom(0, 0, 255); // Vuelve a reactivo en blanco puro
    }
    return state;
}

// Fuerza el color Azul Cyan puro (R=0, G=255, B=255) en todo el teclado cuando está en Modo NX
void housekeeping_task_user(void) {
    if (get_highest_layer(layer_state) == _NX) {
        rgb_matrix_set_color_all(0, 255, 255);
    }
}

// Función para mantener clic central del ratón y arrastrar en NX
#define NX_ROTATE_STEP 25

void nx_mouse_rotate(int8_t x, int8_t y) {
    report_mouse_t report = {0};
    
    // 1. Pulsa botón central del ratón (MB3)
    report.buttons = MOUSE_BTN3;
    host_mouse_send(&report);
    wait_ms(12);
    
    // 2. Mueve el ratón manteniendo botón central pulsado
    report.x = x;
    report.y = y;
    host_mouse_send(&report);
    wait_ms(12);
    
    // 3. Suelta el botón central y detiene movimiento
    report.buttons = 0;
    report.x = 0;
    report.y = 0;
    host_mouse_send(&report);
}

// Control de la ruleta superior izquierda
bool encoder_update_user(uint8_t index, bool clockwise) {
    uint8_t highest_layer = get_highest_layer(layer_state);

    // En capas Fn (MAC_FN o WIN_FN) mantiene el brillo RGB de fábrica
    if (highest_layer == MAC_FN || highest_layer == WIN_FN) {
        if (clockwise) {
            rgb_matrix_increase_val();
        } else {
            rgb_matrix_decrease_val();
        }
        return false;
    }

    // En Modo NX (activado con M4)
    if (highest_layer == _NX) {
        uint8_t mods = get_mods();

        if (mods & MOD_MASK_CTRL) {
            // Ctrl + Ruleta -> Eje Y (arrastre vertical con botón central)
            del_mods(MOD_MASK_CTRL);
            nx_mouse_rotate(0, clockwise ? NX_ROTATE_STEP : -NX_ROTATE_STEP);
            set_mods(mods);
        } 
        else if (mods & MOD_MASK_SHIFT) {
            // Shift + Ruleta -> Eje Z (envía Ctrl+Alt+Izq/Der para asignar en NX)
            del_mods(MOD_MASK_SHIFT);
            tap_code16(clockwise ? LCTL(LALT(KC_RGHT)) : LCTL(LALT(KC_LEFT)));
            set_mods(mods);
        } 
        else {
            // Ruleta sola -> Eje X (arrastre horizontal con botón central)
            nx_mouse_rotate(clockwise ? NX_ROTATE_STEP : -NX_ROTATE_STEP, 0);
        }
        return false;
    }

    // En capas normales (MAC_BASE / WIN_BASE) -> Volumen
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
        KC_MUTE,  KC_ESC,             KC_BRID,  KC_BRIU,  KC_MCTL,  KC_LPAD,  RGB_VAD,  RGB_VAI,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,    KC_VOLU,  KC_SNAP,  KC_SIRI,  RGB_MOD,
                  KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,     KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,
        KC_F13,   KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,              KC_DEL,   KC_END,   KC_PGDN,
        KC_F14,   KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,  KC_NUHS,    KC_ENT,
        KC_F15,   KC_LSFT,  KC_NUBS,  KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,              KC_RSFT,            KC_UP,
        TG(_NX),  KC_LCTL,  KC_LOPT,  KC_LCMD,                                KC_SPC,                                 KC_RCMD,  KC_ROPT,  MO(MAC_FN), KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT),

    [MAC_FN] = LAYOUT_93_iso(
        RGB_TOG,  _______,            KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,     KC_F12,   _______,  _______,  RGB_TOG,
                  _______,  BT_HST1,  BT_HST2,  BT_HST3,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,  RGB_TOG,  RGB_MOD,  RGB_VAI,  RGB_HUI,  RGB_SAI,  RGB_SPI,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,  _______,  RGB_RMOD, RGB_VAD,  RGB_HUD,  RGB_SAD,  RGB_SPD,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  BAT_LVL,  NK_TOGG,  _______,  _______,  _______,  _______,              _______,            _______,
        _______,  _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),

    [WIN_BASE] = LAYOUT_93_iso(
        KC_MUTE,  KC_ESC,             KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6,    KC_F7,    KC_F8,    KC_F9,    KC_F10,   KC_F11,     KC_F12,   KC_PSCR,  KC_CTANA, RGB_MOD,
                  KC_GRV,   KC_1,     KC_2,     KC_3,     KC_4,     KC_5,     KC_6,     KC_7,     KC_8,     KC_9,     KC_0,     KC_MINS,  KC_EQL,     KC_BSPC,  KC_INS,   KC_HOME,  KC_PGUP,
        KC_F13,   KC_TAB,   KC_Q,     KC_W,     KC_E,     KC_R,     KC_T,     KC_Y,     KC_U,     KC_I,     KC_O,     KC_P,     KC_LBRC,  KC_RBRC,              KC_DEL,   KC_END,   KC_PGDN,
        KC_F14,   KC_CAPS,  KC_A,     KC_S,     KC_D,     KC_F,     KC_G,     KC_H,     KC_J,     KC_K,     KC_L,     KC_SCLN,  KC_QUOT,  KC_NUHS,    KC_ENT,
        KC_F15,   KC_LSFT,  KC_NUBS,  KC_Z,     KC_X,     KC_C,     KC_V,     KC_B,     KC_N,     KC_M,     KC_COMM,  KC_DOT,   KC_SLSH,              KC_RSFT,            KC_UP,
        TG(_NX),  KC_LCTL,  KC_LWIN,  KC_LALT,                                KC_SPC,                                 KC_RALT,  KC_RWIN,  MO(WIN_FN), KC_RCTL,  KC_LEFT,  KC_DOWN,  KC_RGHT),

    [WIN_FN] = LAYOUT_93_iso(
        RGB_TOG,  _______,            KC_BRID,  KC_BRIU,  KC_TASK,  KC_FILE,  RGB_VAD,  RGB_VAI,  KC_MPRV,  KC_MPLY,  KC_MNXT,  KC_MUTE,  KC_VOLD,  KC_VOLU,    _______,  _______,  RGB_TOG,
                  _______,  BT_HST1,  BT_HST2,  BT_HST3,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,  RGB_TOG,  RGB_MOD,  RGB_VAI,  RGB_HUI,  RGB_SAI,  RGB_SPI,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,  _______,  RGB_RMOD, RGB_VAD,  RGB_HUD,  RGB_SAD,  RGB_SPD,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  BAT_LVL,  NK_TOGG,  _______,  _______,  _______,  _______,              _______,            _______,
        _______,  _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),

    [_NX] = LAYOUT_93_iso(
        KC_BTN3,  _______,            _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
                  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,    _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,  _______,              _______,            _______,
        TG(_NX),  _______,  _______,  _______,                                _______,                                _______,  _______,  _______,    _______,  _______,  _______,  _______),
};
