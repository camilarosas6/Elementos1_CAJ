#ifndef SENSORES_H
#define SENSORES_H

#include <stdbool.h>
#include <stdint.h>

// Pines originales del codigo MicroPython.
// OJO: si tambien usas un MPU6050 con SDA=GP4, cambia SENSOR_DER_PIN
// a otro GPIO libre (por ejemplo, GP6) y mueve el cable fisico.
#define SENSOR_IZQ_PIN        2u
#define SENSOR_FRENTE_PIN     3u
#define SENSOR_DER_PIN        6u

// FC-51: normalmente OUT=0 indica que hay un obstaculo.
#define SENSOR_ACTIVO_EN_BAJO 1
// 0 = el frente se confirma igual que los laterales (3 de 5 muestras): ignora
// picos falsos por irregularidades de la pared. 1 = una sola deteccion basta.
#define FRENTE_UNA_DETECCION  0
#define MUESTRAS_ESTABLES     10u
#define PERIODO_SENSOR_MS     2u
#define SENSORES_MOSTRAR_AVISOS 0

typedef struct {
    bool izquierda;
    bool frente;
    bool derecha;
} Paredes;

// Configura los tres GPIO como entradas con pull-up y reinicia el filtro.
// Se llama una vez al iniciar la aplicacion.
void sensores_inicializar(void);

// Toma UNA muestra de cada sensor y actualiza su filtro de estabilidad.
// Llamar periodicamente (por ejemplo, cada 2-10 ms) mientras el robot opera.
void sensores_actualizar(void);

// Devuelve inmediatamente el ultimo estado CONFIRMADO, sin esperar.
// true = hay pared; false = camino libre.
Paredes sensores_obtener_estables(void);

// Hace 20 muestreos separados 2 ms y devuelve los estados confirmados.
// BLOQUEA durante ~40 ms; util solo cuando el robot se detiene a decidir.
Paredes sensores_leer_paredes(void);

// Muestra por consola los niveles de los GPIO (sin filtro).
void sensores_imprimir_pines(void);

#endif
