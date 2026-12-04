
#ifndef GIROSCOPIO_H
#define GIROSCOPIO_H

#include <stdbool.h>

// Estados del giroscopio
typedef enum {
    GIRO_CALIBRANDO,  // Calculando el offset; no mover el robot
    GIRO_LISTO,       // Sensor calibrado y disponible
    GIRO_ERROR        // Fallo de inicializacion o comunicacion
} GiroEstado;

// Inicializa I2C0 y configura el sensor.
// Inicia automaticamente la calibracion de 5 segundos.
// Devuelve true si el sensor responde correctamente.
// Llamar una vez al encender el robot, con los motores apagados.
bool giroscopio_init(void);

// Reinicia la calibracion del offset y pone el angulo en 0.
// El robot debe permanecer inmovil durante la calibracion.
// No bloquea el programa: requiere llamar a actualizar().
void giroscopio_calibrar(void);

// IMPORTANTE: LLAMAR CONTINUAMENTE EN EL BUCLE PRINCIPAL.
// Lee el sensor cada 10 ms y acumula el angulo girado.
// Debe ejecutarse durante TODO el recorrido del Micromouse,
// incluso cuando el robot avanza recto o esta detenido.
// Tambien completa la calibracion y detecta fallos I2C.
// No usar sleep_ms() para controlar sus actualizaciones.
void giroscopio_actualizar(void);

// Devuelve el angulo acumulado en grados desde el ultimo
// reinicio o calibracion. Puede ser positivo o negativo.
// Usar para calcular cuanto ha girado el robot.
float giroscopio_angulo(void);

// Devuelve la velocidad angular actual en grados/segundo,
// corregida con el offset y la zona muerta.
// Usar para conocer la rapidez del giro.
float giroscopio_velocidad(void);

// Devuelve el offset calculado durante la calibracion,
// expresado en grados/segundo.
// Util para diagnosticar el error inicial del sensor.
float giroscopio_offset(void);

// Reinicia el angulo acumulado a 0 grados.
// No modifica el offset ni recalibra el sensor.
// Solo funciona cuando el giroscopio esta LISTO.
// Util antes de una prueba o para establecer una referencia.
void giroscopio_cero(void);

// Devuelve true cuando termina la calibracion y el
// giroscopio esta disponible para medir movimientos.
// Verificar antes de permitir que el robot comience a moverse.
bool giroscopio_listo(void);

// Devuelve true si falla la inicializacion o se producen
// 5 errores I2C consecutivos.
// Si devuelve true, el programa principal debe detener
// los motores y pasar al estado de error del Micromouse.
bool giroscopio_error(void);

// Devuelve el estado actual: GIRO_CALIBRANDO,
// GIRO_LISTO o GIRO_ERROR.
// Util para la maquina de estados y diagnosticos.
GiroEstado giroscopio_estado(void);

#endif
