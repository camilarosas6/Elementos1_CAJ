#include "encoder.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"

//contadores de pulsos de los encoders
static volatile int32_t encoder_contador[2] = {0, 0};

// Variables para almacenar el estado anterior de los encoders
static uint8_t encoder_estado_anterior[2] = {0, 0};

// Tabla para identificar el sentido de giro del encoder
static const int8_t encoder_tabla_transicion[4][4] = {
    {0, 1, -1, 0},  // Estado anterior 11
    {-1, 0, 0, 1},  // Estado anterior 10
    {1, 0, 0, -1},  // Estado anterior 01
    {0, -1, 1, 0}   // Estado anterior 00
};

// Leer el estado de los dos canales del encoder
static uint8_t encoder_leer_estado(uint8_t encoder_pulsos) {

    uint8_t a, b;

    if (encoder_pulsos == ENCODER_IZQUIERDO) {

        a = gpio_get(ENCODER_IZQUIERDO_A);
        b = gpio_get(ENCODER_IZQUIERDO_B);

    } else if (encoder_pulsos == ENCODER_DERECHO) {

        a = gpio_get(ENCODER_DERECHO_A);
        b = gpio_get(ENCODER_DERECHO_B);

    }

    return (a << 1) | b; // Devolver el estado en formato binario

}

// Función ISR para manejar las interrupciones de los encoders
static void encoder_irq(uint gpio, uint32_t events){

    uint8_t encoder_pulsos;

    // Determinar qué encoder ha generado la interrupción
    if (gpio == ENCODER_IZQUIERDO_A || gpio == ENCODER_IZQUIERDO_B) {
        encoder_pulsos = ENCODER_IZQUIERDO;
    } else if (gpio == ENCODER_DERECHO_A || gpio == ENCODER_DERECHO_B) {
        encoder_pulsos = ENCODER_DERECHO;
    } else {
        return; // No es un pin de encoder válido
    }

    uint8_t estado_actual = encoder_leer_estado(encoder_pulsos); // Leer el estado actual del encoder
    int8_t delta = encoder_tabla_transicion[encoder_estado_anterior[encoder_pulsos]][estado_actual]; // Determinar el cambio de conteo
    encoder_contador[encoder_pulsos] += delta; // Actualizar el contador de pulsos según la tabla de transición
    encoder_estado_anterior[encoder_pulsos] = estado_actual; // Actualizar el estado anterior del encoder

}

// Configuración de los pines y la interrupción para los encoders
void encoder_init() {

    // Configurar los pines de los encoders como entradas con pull-up
    const uint8_t encoder_pines[4] = {
        ENCODER_IZQUIERDO_A,
        ENCODER_IZQUIERDO_B,
        ENCODER_DERECHO_A,
        ENCODER_DERECHO_B
    };

    const uint32_t events = GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE;

    for (int i = 0; i < 4; i++) {
        gpio_init(encoder_pines[i]);
        gpio_set_dir(encoder_pines[i], GPIO_IN);
        gpio_pull_up(encoder_pines[i]);
    }

    // Inicializar el estado anterior de los encoders
    encoder_estado_anterior[ENCODER_IZQUIERDO] = encoder_leer_estado(ENCODER_IZQUIERDO);
    encoder_estado_anterior[ENCODER_DERECHO] = encoder_leer_estado(ENCODER_DERECHO);

    gpio_set_irq_enabled_with_callback(ENCODER_IZQUIERDO_A, events, true, &encoder_irq);
    gpio_set_irq_enabled(ENCODER_IZQUIERDO_B, events, true);
    gpio_set_irq_enabled(ENCODER_DERECHO_A, events, true);
    gpio_set_irq_enabled(ENCODER_DERECHO_B, events, true);

}

// Consultar el contador de un motor
int32_t encoder_get_count(uint8_t encoder_pulsos) {

    if (encoder_pulsos > ENCODER_DERECHO) {
        return 0;
    }

    uint32_t estado_irq = save_and_disable_interrupts(); // Deshabilitar interrupciones para lectura segura
    int32_t valor = encoder_contador[encoder_pulsos]; // Leer el contador del encoder
    restore_interrupts(estado_irq);

    return valor; // Retornar el valor del contador
}

// Resetear el contador de un motor
void encoder_reset_count(uint8_t encoder_pulsos) {

    if (encoder_pulsos > ENCODER_DERECHO) {
        return;
    }

    uint32_t estado_irq = save_and_disable_interrupts(); // Deshabilitar interrupciones para lectura segura
    encoder_contador[encoder_pulsos] = 0; // Resetear el contador del encoder
    restore_interrupts(estado_irq);

}