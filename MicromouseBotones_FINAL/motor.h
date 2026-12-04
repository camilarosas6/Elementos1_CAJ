#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>
#include "encoder.h"

// Definición de pines del Puente H para el control de motores
#define PWM_A 14
#define A_IN1 16
#define A_IN2 17

#define PWM_B 15
#define B_IN1 18
#define B_IN2 19

#define STANDBY 20      // Pin de standby para habilitar/deshabilitar los motores
#define PWM_TOP 999     // Valor máximo para el ciclo de trabajo del PWM (para un rango de 0 a 1000)

// Definición de direcciones de movimiento
#define ADELANTE 1
#define ATRAS -1
#define DETENIDO 0

// Declaración de funciones para el control de motores
void motor_init(void);
void motor_set(int8_t motor, int8_t direccion, uint16_t velocidad);     // Función para establecer la dirección y velocidad de un motor específico
void motor_stop(int8_t motor);      // Función para detener un motor específico
void motores_stop(void);        // Función para detener ambos motores

#endif