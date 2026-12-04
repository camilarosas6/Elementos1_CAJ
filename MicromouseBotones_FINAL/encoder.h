#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>

// Pines del encoder izquierdo
#define ENCODER_IZQUIERDO_A 10
#define ENCODER_IZQUIERDO_B 11

// Pines del encoder derecho
#define ENCODER_DERECHO_A 12
#define ENCODER_DERECHO_B 13

// Identificador de los encoders
#define ENCODER_IZQUIERDO 0
#define ENCODER_DERECHO 1

// Funciones del encoder
void encoder_init(void);        // Inicializa los encoders
int32_t encoder_get_count(uint8_t encoder_pulsos);  // Obtiene el conteo del encoder especificado
void encoder_reset_count(uint8_t encoder_pulsos);   // Reinicia el conteo del encoder especificado

#endif