#include <stdint.h>
#include "stm32f407g.h"

/*====================================================================
 * 1. MAPA DE PINES SUGERIDO (AJUSTAR A TU CONEXIONADO FISICO)
 *====================================================================
 * PA0  : Boton PARO / INTERRUPCION (EXTI0, activo en LOW con pull-up)
 * PA1  : ADC1_IN1 -> Sensor de lluvia (0..4095 a max 3.3V)
 * PA2  : Boton manual ABRIR (activo en LOW con pull-up)
 * PA3  : Boton manual CERRAR (activo en LOW con pull-up)
 * PA4  : Final de carrera CERRADA (activo en LOW con pull-up)
 * PA5  : DHT11 DATA (bidireccional / open-drain con pull-up)
 * PA6  : TIM3_CH1 -> PWM Ventilador (control PID)
 * PA7  : HC-SR04 TRIG (salida)
 * PB0  : HC-SR04 ECHO (entrada, con divisor resistivo a 3.3V)
 * PB1  : Driver motor ventana IN1
 * PB2  : Driver motor ventana IN2
 *====================================================================*/

/*====================================================================
 * 2. ESPACIO RESERVADO PARA LCD (SE INTEGRARA AL SUBIR LIBRERIA)
 *====================================================================*/
// #include "lcd_driver.h"

/*====================================================================
 * 3. TIPOS Y VARIABLES GLOBALES
 *====================================================================*/
typedef enum {
    VENT_REPOSO = 0,
    VENT_ABRIENDO,
    VENT_CERRANDO,
    VENT_PARO_EMERGENCIA
} EstadoVentana_t;

static volatile EstadoVentana_t g_estado_ventana = VENT_REPOSO;
static volatile uint8_t g_paro_solicitado = 0U;

/* Parametros de control y PID */
static float g_setpoint_temp = 25.0f;
static float g_temp_abrir_auto = 27.0f;
static float g_temp_cerrar_auto = 25.0f;

static float g_kp = 18.0f;
static float g_ki = 1.2f;
static float g_kd = 4.0f;
static float g_pid_integral = 0.0f;
static float g_pid_error_prev = 0.0f;
static uint8_t g_pwm_ventilador = 0U;

static uint16_t g_umbral_lluvia = 200U;
static float g_pos_abierta_cm = 5.5f;
static float g_pos_cerrada_cm = 23.8f;
static float g_tol_pos_cm = 1.0f;

/*====================================================================
 * 4. RETARDO BASADO EN SYSTICK (168 MHz SYSCLK)
 *====================================================================*/
static void delay_ms_systick(uint32_t ms) {
    // Con clksource = 1 (HCLK = 168 MHz), 168000 ciclos = 1 ms
    ADDR_STK_CTRL->enable = 0U;
    ADDR_STK_LOAD->reload = 168000U - 1U;
    ADDR_STK_VAL->current = 0U;
    ADDR_STK_CTRL->clksource = 1U;
    ADDR_STK_CTRL->tickint = 0U;
    ADDR_STK_CTRL->enable = 1U;

    for (uint32_t i = 0; i < ms; i++) {
        while (ADDR_STK_CTRL->countflag == 0U) {
            // Espera 1 ms
        }
    }

    ADDR_STK_CTRL->enable = 0U;
}

static void delay_us_aprox(uint32_t us) {
    // Aproximacion calibrable a 168 MHz
    volatile uint32_t cuentas = us * 28U;
    while (cuentas > 0U) {
        cuentas--;
    }
}

/*====================================================================
 * 5. ACTUADORES (MOTOR VENTANA + PWM VENTILADOR)
 *====================================================================*/
static void motor_detener(void) {
    ADDR_GPIOB_ODR->odr1 = 0U; // IN1 = 0
    ADDR_GPIOB_ODR->odr2 = 0U; // IN2 = 0
}

static void motor_abrir(void) {
    if (g_estado_ventana == VENT_PARO_EMERGENCIA) return;
    ADDR_GPIOB_ODR->odr1 = 1U; // IN1 = 1
    ADDR_GPIOB_ODR->odr2 = 0U; // IN2 = 0
    g_estado_ventana = VENT_ABRIENDO;
}

static void motor_cerrar(void) {
    if (g_estado_ventana == VENT_PARO_EMERGENCIA) return;
    ADDR_GPIOB_ODR->odr1 = 0U; // IN1 = 0
    ADDR_GPIOB_ODR->odr2 = 1U; // IN2 = 1
    g_estado_ventana = VENT_CERRANDO;
}

static void pwm_tim3_ch1_init(void) {
    // Habilitar reloj TIM3 (APB1) y GPIOA (AHB1)
    ADDR_RCC_APB1ENR->tim3en = 1U;
    ADDR_RCC_AHB1ENR->gpioa_en = 1U;

    // PA6 en modo Alternate Function (10) con AF2 (TIM3_CH1)
    ADDR_GPIOA_MODER->moder6 = 2U;
    ADDR_GPIOA_AFRL->AFRL6 = 2U;

    // Suponiendo TIM3 clk = 84 MHz: PSC = 83 -> 1 MHz; ARR = 999 -> PWM de 1 kHz
    ADDR_TIM3_PSC->psc = 83U;
    ADDR_TIM3_ARR->arr_l = 999U;
    ADDR_TIM3_CCR1->ccr1_l = 0U;

    // PWM mode 1 en CH1 (oc1m = 110 = 6) + preload
    ADDR_TIM3_CCMR1->oc1m = 6U;
    ADDR_TIM3_CCMR1->oc1pe = 1U;
    ADDR_TIM3_CCER->cc1e = 1U;
    ADDR_TIM3_CR1->arpe = 1U;
    ADDR_TIM3_CR1->cen = 1U;
}

static void ventilador_set_pwm(uint8_t duty_0_255) {
    g_pwm_ventilador = duty_0_255;
    uint32_t ccr = ((uint32_t)duty_0_255 * 999U) / 255U;
    ADDR_TIM3_CCR1->ccr1_l = (uint16_t)ccr;
}

static void apagar_todo_seguro(void) {
    motor_detener();
    ventilador_set_pwm(0U);
    g_pid_integral = 0.0f;
    g_pid_error_prev = 0.0f;
}

/*====================================================================
 * 6. INTERRUPCION EXTERNA (EXTI0 -> PA0 PARO DE EMERGENCIA)
 *====================================================================*/
static void exti0_paro_init(void) {
    ADDR_RCC_AHB1ENR->gpioa_en = 1U;

    // PA0 como entrada (00) con pull-up interna (01)
    ADDR_GPIOA_MODER->moder0 = 0U;
    ADDR_GPIOA_PUPDR->pupdr0 = 1U;

    // Mapear EXTI0 a Puerto A (0000 en exti0 de SYSCFG_EXTICR1)
    ADDR_SYSCFG_EXTICR1->exti0 = 0U;

    // Habilitar mascara EXTI0 y flanco de bajada (FALLING)
    ADDR_EXTI_IMR->mr0 = 1U;
    ADDR_EXTI_FTSR->tr0 = 1U;

    // Habilitar interrupcion EXTI0 en NVIC ISER0
    ADDR_NVIC_ISER0->exti0 = 1U;
}

void EXTI0_IRQHandler(void) {
    if (ADDR_EXTI_PR->pr0 != 0U) {
        // Limpiar bandera pendiente escribiendo 1
        ADDR_EXTI_PR->pr0 = 1U;

        // Corte inmediato de actuadores
        motor_detener();
        ventilador_set_pwm(0U);
        g_pid_integral = 0.0f;
        g_pid_error_prev = 0.0f;

        g_paro_solicitado = 1U;
        g_estado_ventana = VENT_PARO_EMERGENCIA;
    }
}

/*====================================================================
 * 7. ADC1 PARA SENSOR DE LLUVIA (PA1 -> ADC1_IN1)
 *====================================================================*/
static void adc1_lluvia_init(void) {
    ADDR_RCC_AHB1ENR->gpioa_en = 1U;
    ADDR_RCC_APB2ENR->adc1_en = 1U;

    // PA1 en modo analogico (11)
    ADDR_GPIOA_MODER->moder1 = 3U;

    // Resolucion 12 bits (00)
    ADDR_ADC1_CR1->res = 0U;

    // 1 conversion regular (L = 0) en canal 1 (SQ1 = 1)
    ADDR_ADC1_SQR1->l = 0U;
    ADDR_ADC1_SQR3->sq1 = 1U;

    // Encender ADC1
    ADDR_ADC1_CR2->adon = 1U;
}

static uint16_t leer_adc_lluvia(void) {
    ADDR_ADC1_CR2->swstart = 1U;
    while (ADDR_ADC1_SR->eoc == 0U) {
        // Espera fin de conversion
    }
    return (uint16_t)(ADDR_ADC1_DR->data & 0x0FFFU);
}

/*====================================================================
 * 8. BOTONES MANUALES Y FINAL DE CARRERA
 *====================================================================*/
static void entradas_digitales_init(void) {
    ADDR_RCC_AHB1ENR->gpioa_en = 1U;
    ADDR_RCC_AHB1ENR->gpiob_en = 1U;

    // PA2 (ABRIR), PA3 (CERRAR), PA4 (FC_CERRADA) como entrada con pull-up
    ADDR_GPIOA_MODER->moder2 = 0U;
    ADDR_GPIOA_PUPDR->pupdr2 = 1U;

    ADDR_GPIOA_MODER->moder3 = 0U;
    ADDR_GPIOA_PUPDR->pupdr3 = 1U;

    ADDR_GPIOA_MODER->moder4 = 0U;
    ADDR_GPIOA_PUPDR->pupdr4 = 1U;

    // PB1 y PB2 como salida para driver de motor (01)
    ADDR_GPIOB_MODER->moder1 = 1U;
    ADDR_GPIOB_MODER->moder2 = 1U;
    motor_detener();
}

static uint8_t btn_abrir_presionado(void) {
    return (ADDR_GPIOA_IDR->idr2 == 0U) ? 1U : 0U;
}

static uint8_t btn_cerrar_presionado(void) {
    return (ADDR_GPIOA_IDR->idr3 == 0U) ? 1U : 0U;
}

static uint8_t final_carrera_activo(void) {
    return (ADDR_GPIOA_IDR->idr4 == 0U) ? 1U : 0U;
}

/*====================================================================
 * 9. CONTROL PID DE TEMPERATURA PARA VENTILADOR
 *====================================================================*/
static uint8_t calcular_pid_ventilador(float temp_c, float dt_seg) {
    if (dt_seg <= 0.0f) return g_pwm_ventilador;

    if (temp_c <= g_setpoint_temp) {
        g_pid_integral = 0.0f;
        g_pid_error_prev = 0.0f;
        return 0U;
    }

    float error = temp_c - g_setpoint_temp;
    float p_term = g_kp * error;

    g_pid_integral += error * dt_seg;
    if (g_pid_integral > 150.0f) g_pid_integral = 150.0f;
    if (g_pid_integral < 0.0f)   g_pid_integral = 0.0f;
    float i_term = g_ki * g_pid_integral;

    float d_term = g_kd * ((error - g_pid_error_prev) / dt_seg);
    g_pid_error_prev = error;

    float salida = p_term + i_term + d_term;
    if (salida < 0.0f)   salida = 0.0f;
    if (salida > 255.0f) salida = 255.0f;
    if (salida > 0.0f && salida < 60.0f) salida = 60.0f;

    return (uint8_t)salida;
}

/*====================================================================
 * 10. ESPACIO RESERVADO PARA ACTUALIZAR LCD
 *====================================================================*/
static void actualizar_lcd(float temp_c, uint8_t llueve, uint8_t pwm_fan, EstadoVentana_t estado) {
    (void)temp_c;
    (void)llueve;
    (void)pwm_fan;
    (void)estado;
    // Aqui mostraremos el estado del mecanismo (REPOSO, ABRIENDO, CERRANDO, PARO)
    // y variables en cuanto subas la libreria de la LCD.
}

/*====================================================================
 * 11. MAIN
 *====================================================================*/
int main(void) {
    SystemClock_Config_168MHz();

    exti0_paro_init();
    adc1_lluvia_init();
    entradas_digitales_init();
    pwm_tim3_ch1_init();
    apagar_todo_seguro();

    // --- INICIALIZACION DE LCD (PENDIENTE DE LIBRERIA) ---

    const float dt_lazo_seg = 0.20f; // 200 ms por ciclo
    float temp_simulada_o_dht = 26.0f; // Reemplazar con lectura real de DHT11
    float dist_cm = 15.0f;             // Reemplazar con lectura real de HC-SR04

    while (1) {
        // 1. Verificar estado de paro por interrupcion
        if (g_paro_solicitado != 0U || g_estado_ventana == VENT_PARO_EMERGENCIA) {
            apagar_todo_seguro();

            // Liberar paro cuando el boton PA0 (EXTI0) regrese a nivel alto (1)
            if (ADDR_GPIOA_IDR->idr0 != 0U) {
                delay_ms_systick(50U);
                if (ADDR_GPIOA_IDR->idr0 != 0U) {
                    g_paro_solicitado = 0U;
                    g_estado_ventana = VENT_REPOSO;
                }
            }
            actualizar_lcd(temp_simulada_o_dht, 0U, 0U, g_estado_ventana);
            delay_ms_systick(200U);
            continue;
        }

        // 2. Lecturas de sensores y entradas
        uint16_t adc_lluvia = leer_adc_lluvia();
        uint8_t llueve = (adc_lluvia > g_umbral_lluvia) ? 1U : 0U;
        uint8_t fc_cerrada = final_carrera_activo();

        // 3. Control PID de ventilador por temperatura
        uint8_t pwm_out = calcular_pid_ventilador(temp_simulada_o_dht, dt_lazo_seg);
        ventilador_set_pwm(pwm_out);

        // 4. Logica de ventana: prioridad lluvia > botones manuales > automatico
        if (llueve != 0U) {
            if (fc_cerrada == 0U) {
                motor_cerrar();
            } else {
                motor_detener();
                g_estado_ventana = VENT_REPOSO;
            }
        } else if (btn_abrir_presionado() != 0U) {
            if (dist_cm > (g_pos_abierta_cm + g_tol_pos_cm)) {
                motor_abrir();
            }
        } else if (btn_cerrar_presionado() != 0U) {
            if (fc_cerrada == 0U) {
                motor_cerrar();
            }
        } else {
            // Modo automatico por temperatura
            if (g_estado_ventana == VENT_REPOSO) {
                if (temp_simulada_o_dht >= g_temp_abrir_auto && dist_cm > (g_pos_abierta_cm + g_tol_pos_cm)) {
                    motor_abrir();
                } else if (temp_simulada_o_dht <= g_temp_cerrar_auto && fc_cerrada == 0U) {
                    motor_cerrar();
                }
            }
        }

        // 5. Paro al alcanzar limites
        if (g_estado_ventana == VENT_ABRIENDO && dist_cm <= (g_pos_abierta_cm + g_tol_pos_cm)) {
            motor_detener();
            g_estado_ventana = VENT_REPOSO;
        } else if (g_estado_ventana == VENT_CERRANDO && (fc_cerrada != 0U || dist_cm >= (g_pos_cerrada_cm + 2.0f))) {
            motor_detener();
            g_estado_ventana = VENT_REPOSO;
        }

        // 6. Actualizar LCD (listo para conectar al subir la libreria)
        actualizar_lcd(temp_simulada_o_dht, llueve, g_pwm_ventilador, g_estado_ventana);

        delay_ms_systick(200U);
    }
}
