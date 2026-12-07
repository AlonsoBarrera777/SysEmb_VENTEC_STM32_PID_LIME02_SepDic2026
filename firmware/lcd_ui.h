#ifndef LCD_UI_H
#define LCD_UI_H

#include <stdint.h>

#ifndef ESTADO_VENTANA_T_DEFINED
#define ESTADO_VENTANA_T_DEFINED
typedef enum {
    VENT_REPOSO = 0,
    VENT_ABRIENDO,
    VENT_CERRANDO,
    VENT_PARO_EMERGENCIA
} EstadoVentana_t;
#endif

typedef enum {
    MOTIVO_NINGUNO = 0,
    MOTIVO_LLUVIA,
    MOTIVO_TEMP_ALTA,
    MOTIVO_TEMP_BAJA,
    MOTIVO_MANUAL,
    MOTIVO_PARO,
    MOTIVO_LIMITE
} MotivoAccion_t;

void lcd_ui_init(void);
void lcd_ui_actualizar(float temp_c,
                       float temp_umbral_abrir,
                       uint8_t llueve,
                       uint8_t pwm_fan,
                       EstadoVentana_t estado,
                       MotivoAccion_t motivo);

#endif /* LCD_UI_H */
