#include <stdio.h>

#include <stdint.h>

#include <stdbool.h>

#include <math.h>

#include "pico/stdlib.h"

#include "pico/stdio_usb.h"

#include "motor.h"

#include "encoder.h"

#include "sensores.h"

#include "giroscopio.h"
 
// ---------------- PARAMETROS (calibrar con el robot real) ----------------

#define PWM_AVANCE 300

#define PWM_GIRO 300

#define PULSOS_ENTRADA   100   // avance de una celda

#define PULSOS_RETROCESO 100   // retroceso en callejon

#define PULSOS_GIRO_90   300   // SOLO respaldo si el giroscopio falla

// Holgura en las vueltas (los sensores estan adelante del eje de las ruedas):

#define PULSOS_ANTES_DER  40   // avanza esto ANTES de girar a la derecha (centra el eje en la abertura). Subir si choca la esquina interior

#define PULSOS_SEPARACION 30   // retrocede esto ANTES de girar a la izquierda frente a una pared. Subir si roza el frente

#define LIMITE_MS 2500         // tiempo maximo de un avance

#define LIMITE_GIRO_MS 3000    // tiempo maximo de un giro

#define PASO_MS 10

#define SIGNO_MOTOR_IZQ 1

#define SIGNO_MOTOR_DER -1
 
// Giros con giroscopio

#define ANTICIPO_GIRO_S 0.04f  // frena antes para compensar la inercia (subir si se pasa, bajar si se queda corto)

#define TOL_SUBGIRO     8.0f   // si queda a mas de estos grados, corrige con un segundo impulso
 
// Avance: tras este numero de avances seguidos sin completarse (rueda atorada) se detiene todo

#define FALLOS_AVANCE_MAX 3
 
// 1 = en callejon (3 paredes) retrocede y da vuelta de 180 con el giroscopio

// 0 = en callejon solo retrocede

#define CALLEJON_GIRA_180 1
 
// 1 = imprime por USB (terminal serie) lo que lee y decide el robot.

#define DEBUG_SERIAL 0
 
#if DEBUG_SERIAL

#define LOG(...) printf(__VA_ARGS__)

#else

#define LOG(...) ((void)0)

#endif
 
#define BOTON_INICIO 21u

#define BOTON_PARO 22u

#define ANTIRREBOTE_MS 30u
 
typedef enum { TR_OK, TR_PARO, TR_TIMEOUT } Resultado;
 
static void mover(int izq, int der) {

    motor_set(ENCODER_IZQUIERDO, (izq < 0 ? ATRAS : ADELANTE)*SIGNO_MOTOR_IZQ, izq < 0 ? -izq : izq);

    motor_set(ENCODER_DERECHO, (der < 0 ? ATRAS : ADELANTE)*SIGNO_MOTOR_DER, der < 0 ? -der : der);

}

static int64_t distancia(uint8_t id, int32_t inicio) {

    int64_t d = (int64_t)encoder_get_count(id) - inicio;

    return d < 0 ? -d : d;

}

static void detener(void) {

    motores_stop();

    gpio_put(STANDBY, 0);

}

// Tambien mantiene vivo el giroscopio: TODA espera pasa por aqui.

static bool paro(void) {

    giroscopio_actualizar();

    if (!gpio_get(BOTON_PARO)) { detener(); return true; }

    return false;

}

static bool espera(uint32_t ms) {

    for (uint32_t i=0; i<ms; ++i) {

        if (paro()) return false;

        sleep_ms(1);

    }

    return !paro();

}

static void esperar_inicio(void) {

    detener();

    // Exigir una nueva pulsacion, no arrancar con el boton sostenido.

    while (!gpio_get(BOTON_INICIO) || !gpio_get(BOTON_PARO)) sleep_ms(5);

    while (true) {

        if (gpio_get(BOTON_PARO) && !gpio_get(BOTON_INICIO)) {

            if (espera(ANTIRREBOTE_MS) && !gpio_get(BOTON_INICIO)) {

                if (!paro()) { gpio_put(STANDBY, 1); return; }

            }

            while (!gpio_get(BOTON_INICIO)) sleep_ms(5);

        }

        sleep_ms(5);

    }

}

static bool leer(Paredes *p) {

    for (unsigned i=0; i<MUESTRAS_ESTABLES*2u; ++i) {

        if (paro()) return false;

        sensores_actualizar();

        if (!espera(PERIODO_SENSOR_MS)) return false;

    }

    *p = sensores_obtener_estables();

    return true;

}

static Resultado tramo(int izq, int der, int objetivo, bool vigilar_frente) {

    int32_t a = encoder_get_count(ENCODER_IZQUIERDO);

    int32_t b = encoder_get_count(ENCODER_DERECHO);

    uint32_t inicio = to_ms_since_boot(get_absolute_time());

    while (true) {

        if (paro()) return TR_PARO;

        sensores_actualizar();

        if (vigilar_frente && sensores_obtener_estables().frente) {

            motores_stop(); return TR_OK;

        }

        int64_t x = distancia(ENCODER_IZQUIERDO,a);

        int64_t y = distancia(ENCODER_DERECHO,b);

        if (x >= objetivo && y >= objetivo) { motores_stop(); return TR_OK; }

        if (to_ms_since_boot(get_absolute_time()) - inicio >= LIMITE_MS) {

            motores_stop(); return TR_TIMEOUT;

        }

        mover(x >= objetivo ? 0 : izq, y >= objetivo ? 0 : der);

        if (!espera(PASO_MS)) return TR_PARO;

    }

}
 
// ---------------- GIROS ----------------
 
// Respaldo: giro medido con encoders (si el giroscopio no esta disponible).

static bool giro_encoders(int sentido, int grados) {

    motores_stop();

    if (!espera(100)) return false;

    Resultado r = tramo(sentido*PWM_GIRO, -sentido*PWM_GIRO,

                        PULSOS_GIRO_90 * grados / 90, false);

    if (r == TR_TIMEOUT) detener();

    return r == TR_OK && espera(100);

}
 
// Gira hasta acumular 'grados' (valor absoluto, no depende del signo del sensor).

static bool girar_hasta(int sentido, float grados) {

    uint32_t inicio = to_ms_since_boot(get_absolute_time());

    while (true) {

        if (paro()) return false;

        if (giroscopio_error()) { detener(); return false; }

        float recorrido = fabsf(giroscopio_angulo());

        float anticipo = fabsf(giroscopio_velocidad()) * ANTICIPO_GIRO_S;

        if (recorrido + anticipo >= grados) { motores_stop(); return true; }

        if (to_ms_since_boot(get_absolute_time()) - inicio >= LIMITE_GIRO_MS) {

            detener(); return false;

        }

        mover(sentido*PWM_GIRO, -sentido*PWM_GIRO);

        if (!espera(2)) return false;

    }

}
 
// sentido: 1 = derecha, -1 = izquierda. grados: 90 o 180.

static bool giro(int sentido, int grados) {

    if (!giroscopio_listo()) return giro_encoders(sentido, grados);

    motores_stop();

    if (!espera(150)) return false;          // quieto antes de medir

    giroscopio_cero();

    if (!girar_hasta(sentido, (float)grados)) return false;

    if (!espera(150)) return false;          // deja que termine la inercia

    float rec = fabsf(giroscopio_angulo());

    if (grados - rec > TOL_SUBGIRO) {        // se quedo corto: un impulso mas

        if (!girar_hasta(sentido, (float)grados)) return false;

        if (!espera(100)) return false;

        rec = fabsf(giroscopio_angulo());

    }

    LOG("GIRO pedido=%d medido=%.1f\n", grados, (double)rec);

    return true;

}
 
// ---------------- LOGICA DE DECISION ----------------
 
// Sensores FC-51: cada modulo tiene 2 LED (encendido + deteccion).

//   2 LED encendidos = obstaculo detectado (true)

//   1 LED encendido  = libre (false)

typedef enum { ACC_ATRAS, ACC_ADELANTE, ACC_DERECHA, ACC_IZQUIERDA } Accion;
 
static Accion decidir(Paredes p) {

    // Los 3 sensores con 2 LED -> callejon.

    if (p.izquierda && p.frente && p.derecha) return ACC_ATRAS;

    // Solo los laterales con 2 LED (frente libre) -> avanzar.

    if (p.izquierda && p.derecha && !p.frente) return ACC_ADELANTE;

    // Frente y derecha con 2 LED (pared) -> girar a la izquierda.

    if (p.frente && p.derecha) return ACC_IZQUIERDA;

    // Sensor derecho con 1 LED (libre) -> girar a la derecha.

    if (!p.derecha) return ACC_DERECHA;

    // Derecha con pared y frente libre -> avanzar.

    return ACC_ADELANTE;

}
 
// Prioriza avanzar: avanzar se decide de inmediato; cualquier otra accion

// (girar o retroceder) se confirma con una segunda lectura con el robot

// detenido, para ignorar lecturas falsas por irregularidades de la pared.

// Si las dos lecturas no coinciden y el frente esta libre, avanza.

static bool decidir_confirmado(Paredes *p, Accion *a) {

    Accion a1 = decidir(*p);

    if (a1 == ACC_ADELANTE) { *a = a1; return true; }

    motores_stop();

    Paredes q;

    if (!leer(&q)) return false;

    Accion a2 = decidir(q);

    *p = q;

    *a = (a2 == a1) ? a1 : (q.frente ? a2 : ACC_ADELANTE);

    return true;

}
 
// Cuenta avances fallidos seguidos; false = hay que detener todo.

static bool avance_ok(Resultado r, int *fallos) {

    if (r == TR_PARO) return false;

    if (r == TR_TIMEOUT) {

        if (++*fallos >= FALLOS_AVANCE_MAX) { detener(); return false; }

    } else {

        *fallos = 0;

    }

    return true;

}
 
int main(void) {

#if DEBUG_SERIAL

    stdio_init_all();

    // Espera hasta 8 s a que abras el monitor serie para no perder mensajes.

    for (int i = 0; i < 160 && !stdio_usb_connected(); ++i) sleep_ms(50);

#endif

    gpio_init(BOTON_INICIO); gpio_set_dir(BOTON_INICIO, GPIO_IN); gpio_pull_up(BOTON_INICIO);

    gpio_init(BOTON_PARO); gpio_set_dir(BOTON_PARO, GPIO_IN); gpio_pull_up(BOTON_PARO);

    motor_init(); detener();

    encoder_init(); sensores_inicializar();
 
    // Giroscopio: calibra ~5 s con el robot QUIETO y los motores apagados.

    if (giroscopio_init()) {

        LOG("Calibrando giroscopio (~5 s). No muevas el robot...\n");

        while (giroscopio_estado() == GIRO_CALIBRANDO) {

            giroscopio_actualizar();

            sleep_ms(1);

        }

    }

    LOG("\n=== Micromouse listo. Giroscopio: %s. Presiona el boton de inicio (GP21) ===\n",

        giroscopio_listo() ? "OK" : "NO DISPONIBLE (giros por encoders)");
 
    while (true) {

        esperar_inicio();

        LOG("Inicio!\n");

        int fallos = 0;

        while (!paro()) {

            Paredes p;

            Accion a;

            if (!leer(&p)) break;

            if (!decidir_confirmado(&p, &a)) break;

            static const char *const nombre_accion[] = {"ATRAS", "ADELANTE", "DERECHA", "IZQUIERDA"};

            LOG("IZQ=%d FRENTE=%d DER=%d (1=pared/2 LED) -> %s\n",

                p.izquierda, p.frente, p.derecha, nombre_accion[a]);
 
            Resultado r = TR_OK;

            if (a == ACC_ATRAS) {

                // Retrocede sin vigilar el sensor frontal (esta tapado).

                r = tramo(-PWM_AVANCE, -PWM_AVANCE, PULSOS_RETROCESO, false);

                if (!avance_ok(r, &fallos)) break;

#if CALLEJON_GIRA_180

                if (r == TR_OK && !giro(1, 180)) break;

#endif

            } else {

                if (a == ACC_DERECHA) {

                    // Avanza un poco para que el eje quede a la altura de la abertura.

                    r = tramo(PWM_AVANCE, PWM_AVANCE, PULSOS_ANTES_DER, true);

                    if (!avance_ok(r, &fallos)) break;

                    if (!giro(1, 90)) break;

                } else if (a == ACC_IZQUIERDA) {

                    // Se separa de la pared frontal para no rozarla al pivotar.

                    r = tramo(-PWM_AVANCE, -PWM_AVANCE, PULSOS_SEPARACION, false);

                    if (!avance_ok(r, &fallos)) break;

                    if (!giro(-1, 90)) break;

                }

                if (!leer(&p)) break;

                if (!p.frente) {

                    r = tramo(PWM_AVANCE, PWM_AVANCE, PULSOS_ENTRADA, true);

                    if (!avance_ok(r, &fallos)) break;

                }

            }

            motores_stop();

            if (!espera(50)) break;

        }

        detener();

    }

}
 