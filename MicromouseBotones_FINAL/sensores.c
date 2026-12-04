#include "sensores.h"

#include <stdio.h>
#include "pico/stdlib.h"

#define N_SENSORES 3u

static const uint pines[N_SENSORES] = {
    SENSOR_IZQ_PIN, SENSOR_FRENTE_PIN, SENSOR_DER_PIN
};
static const char *const nombres[N_SENSORES] = {
    "IZQUIERDO", "FRONTAL", "DERECHO"
};
static bool estable[N_SENSORES];
#define VENTANA 5u
#define UMBRAL 3u
static bool historial[N_SENSORES][VENTANA];
static uint8_t suma[N_SENSORES];
static uint8_t posicion;

static bool hay_pared(bool valor_pin) {
#if SENSOR_ACTIVO_EN_BAJO
    return !valor_pin;
#else
    return valor_pin;
#endif
}

void sensores_inicializar(void) {
    posicion = 0;
    for (uint i = 0; i < N_SENSORES; ++i) {
        gpio_init(pines[i]);
        gpio_set_dir(pines[i], GPIO_IN);
        gpio_pull_up(pines[i]);
        // Estado inicial conservador hasta confirmar camino libre.
        estable[i] = true;
        suma[i] = VENTANA;
        for (uint j = 0; j < VENTANA; ++j) historial[i][j] = true;
    }
}

void sensores_actualizar(void) {
    for (uint i = 0; i < N_SENSORES; ++i) {
        bool valor = gpio_get(pines[i]);
        bool ahora = hay_pared(valor);

        suma[i] -= historial[i][posicion];
        historial[i][posicion] = ahora;
        suma[i] += ahora;
        bool anterior = estable[i];
        // Frente: una deteccion basta para detener el avance.
        // Laterales: confirmar cambios con 18 de 20 muestras.
        if ((FRENTE_UNA_DETECCION && i == 1u && ahora) || suma[i] >= UMBRAL) estable[i] = true;
        else if (suma[i] <= VENTANA - UMBRAL) estable[i] = false;
#if SENSORES_MOSTRAR_AVISOS
        if (anterior != estable[i]) {
            printf("   [AVISO] Sensor %s: %s (GP%u=%d)\n",
                   nombres[i], estable[i] ? "PARED" : "LIBRE",
                   pines[i], (int)valor);
        }
#else
        (void)anterior;
#endif
    }
    posicion = (posicion + 1u) % VENTANA;
}

Paredes sensores_obtener_estables(void) {
    Paredes p = {estable[0], estable[1], estable[2]};
    return p;
}

Paredes sensores_leer_paredes(void) {
    for (uint i = 0; i < MUESTRAS_ESTABLES * 2u; ++i) {
        sensores_actualizar();
        sleep_ms(PERIODO_SENSOR_MS);
    }
    return sensores_obtener_estables();
}

void sensores_imprimir_pines(void) {
    printf("GP%u=%d GP%u=%d GP%u=%d (%d=pared, %d=libre)",
           SENSOR_IZQ_PIN, (int)gpio_get(SENSOR_IZQ_PIN),
           SENSOR_FRENTE_PIN, (int)gpio_get(SENSOR_FRENTE_PIN),
           SENSOR_DER_PIN, (int)gpio_get(SENSOR_DER_PIN),
           SENSOR_ACTIVO_EN_BAJO ? 0 : 1,
           SENSOR_ACTIVO_EN_BAJO ? 1 : 0);
}
