#include "lcd_ui.h"
#include <stdio.h>
#include <string.h>

/* Conecta aqui tu libreria de LCD cuando la subas al repositorio */
static void lcd_hw_clear(void) {
    /* lcd_clear(); */
}

static void lcd_hw_set_cursor(uint8_t fila, uint8_t col) {
    (void)fila;
    (void)col;
    /* lcd_set_cursor(fila, col); */
}

static void lcd_hw_print(const char *texto) {
    (void)texto;
    /* lcd_print(texto); */
}

void lcd_ui_init(void) {
    /* lcd_init(); */
    lcd_hw_clear();
}

void lcd_ui_actualizar(float temp_c,
                       float temp_umbral_abrir,
                       uint8_t llueve,
                       uint8_t pwm_fan,
                       EstadoVentana_t estado,
                       MotivoAccion_t motivo) {
    static char s_l1_prev[21] = "";
    static char s_l2_prev[21] = "";

    char l1[21];
    char l2[21];

    uint8_t fan_pct = (uint8_t)(((uint32_t)pwm_fan * 100U) / 255U);
    int temp_ent = (int)temp_c;
    int temp_dec = (int)((temp_c - (float)temp_ent) * 10.0f);
    if (temp_dec < 0) temp_dec = -temp_dec;

    if (estado == VENT_PARO_EMERGENCIA) {
        snprintf(l1, sizeof(l1), "PARO DE EMERGENCIA");
        snprintf(l2, sizeof(l2), "SOLTAR PA0 P/REINIC");
    } else if (llueve != 0U) {
        snprintf(l1, sizeof(l1), "LLUVIA: CERRAR VENT.");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else if (estado == VENT_ABRIENDO && motivo == MOTIVO_TEMP_ALTA) {
        snprintf(l1, sizeof(l1), "TEMP ALTA: ABRIR VEN");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else if (estado == VENT_CERRANDO && motivo == MOTIVO_TEMP_BAJA) {
        snprintf(l1, sizeof(l1), "TEMP BAJA: CERRAR VE");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else if (estado == VENT_ABRIENDO) {
        snprintf(l1, sizeof(l1), "ABRIENDO VENTANA");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else if (estado == VENT_CERRANDO) {
        snprintf(l1, sizeof(l1), "CERRANDO VENTANA");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else if (temp_c >= temp_umbral_abrir) {
        snprintf(l1, sizeof(l1), "TEMP ALTA: ABRIR VEN");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    } else {
        snprintf(l1, sizeof(l1), "VENTANA EN REPOSO");
        snprintf(l2, sizeof(l2), "T:%d.%dC  FAN:%u%%", temp_ent, temp_dec, (unsigned)fan_pct);
    }

    if (strncmp(l1, s_l1_prev, 20) != 0 || strncmp(l2, s_l2_prev, 20) != 0) {
        strncpy(s_l1_prev, l1, 20);
        s_l1_prev[20] = '\0';
        strncpy(s_l2_prev, l2, 20);
        s_l2_prev[20] = '\0';

        lcd_hw_clear();
        lcd_hw_set_cursor(0, 0);
        lcd_hw_print(l1);
        lcd_hw_set_cursor(1, 0);
        lcd_hw_print(l2);
    }
}
