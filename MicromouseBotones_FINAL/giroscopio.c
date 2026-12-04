
#include "giroscopio.h"

#include <stdint.h>
#include <stddef.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"

// ---------------- CONFIGURACION ----------------

#define MPU_ADDR       0x68
#define MPU_ID         0x70

#define I2C_PORT       i2c0
#define SDA_PIN        4
#define SCL_PIN        5
#define I2C_FREQ       400000

#define TIMEOUT_US     350
#define PERIODO_US     10000
#define MUESTRAS_CAL   500

// Zona muerta para reducir deriva
#define ZONA_MUERTA    0.2f

// ---------------- VARIABLES ----------------

static GiroEstado estado = GIRO_ERROR;

static float offset_z = 0.0f;
static float velocidad_z = 0.0f;
static float angulo_z = 0.0f;
static float suma_cal = 0.0f;

static int muestras = 0;
static int fallos_i2c = 0;

static uint64_t tiempo_anterior = 0;
static uint64_t proxima_lectura = 0;

// ---------------- FUNCIONES INTERNAS I2C ----------------

static bool escribir_registro(uint8_t reg,
                              uint8_t valor) {
    uint8_t datos[2] = {reg, valor};

    int r = i2c_write_timeout_us(
        I2C_PORT, MPU_ADDR,
        datos, 2, false, TIMEOUT_US
    );

    return r == 2;
}

static bool leer_registros(uint8_t reg,
                           uint8_t *datos,
                           size_t cantidad) {

    int r = i2c_write_timeout_us(
        I2C_PORT, MPU_ADDR,
        &reg, 1, true, TIMEOUT_US
    );

    if (r != 1) return false;

    r = i2c_read_timeout_us(
        I2C_PORT, MPU_ADDR,
        datos, cantidad, false, TIMEOUT_US
    );

    return r == (int)cantidad;
}

// ---------------- INICIALIZACION ----------------

bool giroscopio_init(void) {
    estado = GIRO_ERROR;

    i2c_init(I2C_PORT, I2C_FREQ);

    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);

    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    uint8_t id = 0;

    // Leer WHO_AM_I
    if (!leer_registros(0x75, &id, 1))
        return false;

    // Tu modulo responde 0x70
    if (id != MPU_ID)
        return false;

    // Despertar sensor
    if (!escribir_registro(0x6B, 0x01))
        return false;

    // Rango +/-250 grados por segundo
    if (!escribir_registro(0x1B, 0x00))
        return false;

    // Filtro digital
    if (!escribir_registro(0x1A, 0x03))
        return false;

    // Iniciar calibracion automaticamente
    giroscopio_calibrar();

    return true;
}

// ---------------- LECTURA DEL EJE Z ----------------

static bool leer_giro_z(float *velocidad) {
    uint8_t datos[2];

    // GYRO_ZOUT_H y GYRO_ZOUT_L
    if (!leer_registros(0x47, datos, 2))
        return false;

    uint16_t combinado =
        ((uint16_t)datos[0] << 8) | datos[1];

    int32_t raw = (combinado >= 32768)
        ? (int32_t)combinado - 65536
        : (int32_t)combinado;

    // Sensibilidad para +/-250 grados/s
    *velocidad = raw / 131.0f;

    return true;
}

// ---------------- CALIBRACION ----------------

void giroscopio_calibrar(void) {
    estado = GIRO_CALIBRANDO;

    suma_cal = 0.0f;
    muestras = 0;
    fallos_i2c = 0;

    offset_z = 0.0f;
    velocidad_z = 0.0f;
    angulo_z = 0.0f;

    tiempo_anterior = 0;
    proxima_lectura = time_us_64() + PERIODO_US;
}

// ---------------- ACTUALIZACION PERIODICA ----------------

void giroscopio_actualizar(void) {

    if (estado == GIRO_ERROR)
        return;

    uint64_t ahora = time_us_64();

    // Solo leer cuando toque
    if (ahora < proxima_lectura)
        return;

    proxima_lectura = ahora + PERIODO_US;

    float lectura;

    if (!leer_giro_z(&lectura)) {
        fallos_i2c++;

        // No integrar un periodo con lectura fallida
        tiempo_anterior = 0;

        if (fallos_i2c >= 5) {
            estado = GIRO_ERROR;
        }

        return;
    }

    // Comunicacion exitosa
    fallos_i2c = 0;

    if (estado == GIRO_CALIBRANDO) {
        suma_cal += lectura;
        muestras++;

        if (muestras >= MUESTRAS_CAL) {
            offset_z = suma_cal / muestras;

            angulo_z = 0.0f;
            velocidad_z = 0.0f;
            tiempo_anterior = ahora;

            estado = GIRO_LISTO;
        }

        return;
    }

    if (estado == GIRO_LISTO) {

        velocidad_z = lectura - offset_z;

        // Ignorar pequenas velocidades residuales
        if (velocidad_z > -ZONA_MUERTA &&
            velocidad_z < ZONA_MUERTA) {
            velocidad_z = 0.0f;
        }

        // Integracion angular con tiempo real
        if (tiempo_anterior != 0) {
            float dt =
                (ahora - tiempo_anterior) / 1000000.0f;

            angulo_z += velocidad_z * dt;
        }

        tiempo_anterior = ahora;
    }
}

// ---------------- CONSULTAR MEDICIONES ----------------

float giroscopio_angulo(void) {
    return angulo_z;
}

float giroscopio_velocidad(void) {
    return velocidad_z;
}

float giroscopio_offset(void) {
    return offset_z;
}

// ---------------- REINICIAR REFERENCIA ----------------

void giroscopio_cero(void) {
    if (estado == GIRO_LISTO) {
        angulo_z = 0.0f;
        tiempo_anterior = 0;
    }
}

// ---------------- CONSULTAR ESTADOS ----------------

bool giroscopio_listo(void) {
    return estado == GIRO_LISTO;
}

bool giroscopio_error(void) {
    return estado == GIRO_ERROR;
}

GiroEstado giroscopio_estado(void) {
    return estado;
}
