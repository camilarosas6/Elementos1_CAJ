#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"

// Tamaño del buffer de línea y número máximo de argumentos
#define LINE_BUFFER_SIZE 64
#define MAX_ARGS         4

// Configuración del bus I2C
#define I2C_PUERTO       i2c0
#define I2C_SDA_PIN      4
#define I2C_SCL_PIN      5 
#define I2C_VELOCIDAD_HZ 100000

#define I2C_TIMEOUT_US 2000     // Tiempo máximo de espera por transacción: 2000 us = 2 ms
#define COMMAND_COUNT (sizeof(commands) / sizeof(commands[0]))      // Cantidad de comandos registrados

// Dirección y registros del MPU6050
#define MPU_DIRECCION 0x68
#define MPU_WHO_AM_I  0x75
#define MPU_PWR_MGMT_1 0x6B
#define MPU_GYRO_CONFIG 0x1B
#define MPU_GYRO_ZOUT_H 0x47
#define PERIODO_GYRO_US 10000u
#define MUESTRAS_CAL 200u

// Contadores de errores I2C
static uint32_t errores_nack = 0;
static uint32_t errores_timeout = 0;

// Velocidad real configurada en el bus
static uint velocidad_real_i2c = 0;

// Variable para almacenar el ángulo de giro en Z
static float angulo_z = 0.0f;

// Sensibilidad del giroscopio en Z (grados/s por bit)
static float sensibilidad_muestreo_z = 0.0f;
static uint64_t proxima_muestra_gyro_us = 0;
static uint64_t ultima_muestra_gyro_us = 0;
static int mpu_leer_sensibilidad_z(float *sensibilidad_z);

// Variables para la calibración del giroscopio
static bool calibrando = false;
static unsigned int muestras_cal = 0;
static int32_t suma_cal = 0;
static float offset_z_dps = 0.0f;

// Declaración de los comandos
static int cmd_scan(int argc, char **argv);
static int cmd_whoami(int argc, char **argv);
static int cmd_wake(int argc, char **argv);
static int cmd_errores(int argc, char **argv);
static int cmd_vel(int argc, char **argv);
static int cmd_gyro(int argc, char **argv);
static int cmd_cero(int argc, char **argv);
static int cmd_angulo(int argc, char **argv);
static int cmd_cal(int argc, char **argv);

// Definición del tipo de función para los comandos
typedef int (*command_handler_t)(int argc, char **argv);

// Información de cada comando
typedef struct {
    const char *nombre;
    const char *descripcion;
    command_handler_t comando;
} command_t;

// Tabla de comandos
static const command_t commands[] = {
    {"scan", "Buscar dispositivos I2C", cmd_scan},
    {"whoami", "Leer registro WHO_AM_I del MPU6050", cmd_whoami},
    {"wake", "Despertar al sensor MPU6050", cmd_wake},
    {"errores", "Mostrar contadores de errores I2C", cmd_errores},
    {"vel", "Cambiar velocidad I2C: vel 100 o vel 400", cmd_vel},
    {"gyro", "Leer velocidad de giro en Z", cmd_gyro},
    {"cero", "Reiniciar el angulo acumulado", cmd_cero},
    {"angulo", "Mostrar el angulo acumulado en Z", cmd_angulo},
    {"cal", "Calibrar el giroscopio en reposo", cmd_cal}
};

// Función para inicializar el bus I2C
static uint configurar_i2c(void){

    // Inicializa el bus I2C con la velocidad de 100 kHz
    uint velocidad_real = i2c_init(I2C_PUERTO,I2C_VELOCIDAD_HZ);        

    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);          // Configura el pin 4 como función I2C para SDA
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);          // Configura el pin 5 como función I2C para SCL

    // Habilita las resistencias pull-up internas para los pines SDA y SCL
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    return velocidad_real;
}

// Leer uno o varios registros consecutivos del MPU6050.
static int mpu_leer(uint8_t registro, uint8_t *datos, size_t cantidad){

    // Indicar qué registro queremos leer, sin enviar STOP.
    int resultado = i2c_write_timeout_us(I2C_PUERTO, MPU_DIRECCION, &registro, 1, true, I2C_TIMEOUT_US);

    // Leer únicamente si se pudo enviar el número de registro.
    if (resultado == 1) {
        resultado = i2c_read_timeout_us(I2C_PUERTO, MPU_DIRECCION, datos, cantidad, false, I2C_TIMEOUT_US);
    }

    if (resultado == PICO_ERROR_GENERIC) {
        errores_nack++;
    }
    else if (resultado == PICO_ERROR_TIMEOUT) {
        errores_timeout++;
    }
    return resultado;
}

// Escribir un valor en un registro del sensor.
static int mpu_escribir(uint8_t registro, uint8_t valor)
{
    uint8_t datos[2] = {registro, valor};

    int resultado = i2c_write_timeout_us(I2C_PUERTO, MPU_DIRECCION, datos, 2, false, I2C_TIMEOUT_US);

    if (resultado == PICO_ERROR_GENERIC) {
        errores_nack++;
    }
    else if (resultado == PICO_ERROR_TIMEOUT) {
        errores_timeout++;
    }
    return resultado;
}

static int cmd_scan(int argc, char **argv){
    (void)argv;

    // scan debe escribirse sin argumentos adicionales.
    if (argc != 1) {
        printf("Error: Comando desconocido\n");
        return -1;
    }

    unsigned int encontrados = 0;       // Contador de dispositivos encontrados
    printf("Buscando dispositivos I2C...\n>");

    // Escanea todas las direcciones posibles de 7 bits (0x08 a 0x77)
    for (unsigned int direccion = 0x08; direccion <= 0x77; direccion++) {

        uint8_t dato;       // Variable para almacenar el dato leído del dispositivo I2C
        int resultado = i2c_read_timeout_us(I2C_PUERTO, direccion, &dato, 1, false, I2C_TIMEOUT_US);

        if (resultado == 1) {
            printf("Dispositivo en 0x%02X\n", direccion);
            encontrados++;
        } 
        else if (resultado == PICO_ERROR_GENERIC) {
            errores_nack++;
        }
        else if (resultado == PICO_ERROR_TIMEOUT) {
            errores_timeout++;
        }
        else {
            printf("Error %d en 0x%02X\n", resultado, direccion);
        }
    }

    printf("Dispositivos encontrados: %u\n", encontrados);
    return 0;
}

static int cmd_whoami(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: whoami\n");
        return -1;
    }

    uint8_t valor = 0;

    int resultado = mpu_leer(
        MPU_WHO_AM_I,
        &valor,
        1
    );

    if (resultado != 1) {
        printf("Error I2C: %d\n", resultado);
        return -1;
    }

    printf("WHO_AM_I: 0x%02X\n", (unsigned int)valor);

    return 0;
}

static int cmd_wake(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: wake\n");
        return -1;
    }

    // Escribir 0x00 para desactivar el modo de reposo.
    int resultado = mpu_escribir(MPU_PWR_MGMT_1, 0x00);

    if (resultado != 2) {
        printf("Error I2C al despertar: %d\n", resultado);
        return -1;
    }

    // Leer el registro para comprobar el estado.
    uint8_t estado = 0;

    resultado = mpu_leer(MPU_PWR_MGMT_1, &estado, 1);

    if (resultado != 1) {
        printf("Error I2C al verificar: %d\n", resultado);
        return -1;
    }

    // El bit 6 indica si el sensor está en reposo.
    if ((estado & 0x40) != 0) {
        printf("Error: el sensor sigue en reposo\n");
        return -1;
    }

    resultado = mpu_leer_sensibilidad_z(&sensibilidad_muestreo_z);
    if (resultado != 1) {
        sensibilidad_muestreo_z = 0.0f;
        printf("Error I2C al leer el rango: %d\n", resultado);
        return -1;
    }

    ultima_muestra_gyro_us = 0;
    printf("ok: PWR_MGMT_1 = 0x%02X\n", (unsigned int)estado);
    return 0;
}

static int cmd_errores(int argc, char **argv)
{
    (void)argv;

    // errores debe escribirse sin argumentos adicionales.
    if (argc != 1) {
        printf("Error: uso correcto: errores\n");
        return -1;
    }

    // Mostrar los errores acumulados desde el arranque.
    printf("Errores I2C:\n");
    printf("  NACK: %lu\n", (unsigned long)errores_nack);
    printf("  Timeout: %lu\n", (unsigned long)errores_timeout);

    return 0;
}

static int cmd_vel(int argc, char **argv)
{
    // Se requiere un argumento: 100 o 400 kHz.
    if (argc != 2) {
        printf("Error: uso correcto: vel <100 | 400>\n");
        return -1;
    }

    uint velocidad_solicitada;

    if (strcmp(argv[1], "100") == 0) {
        velocidad_solicitada = 100000;
    } else if (strcmp(argv[1], "400") == 0) {
        velocidad_solicitada = 400000;
    } else {
        printf("Error: velocidad permitida: 100 o 400 kHz\n");
        return -1;
    }

    // Actualizar el bus y guardar la velocidad que devuelve el SDK.
    velocidad_real_i2c = i2c_set_baudrate(I2C_PUERTO, velocidad_solicitada);
    printf("Velocidad del bus: %u Hz\n", velocidad_real_i2c);

    return 0;
}

static int mpu_leer_gyro_z(int16_t *crudo)
{
    uint8_t datos[2];
    int resultado = mpu_leer(MPU_GYRO_ZOUT_H, datos, 2);

    if (resultado == 2) {
        // Unir el byte alto y el byte bajo de la misma muestra.
        uint16_t bits = ((uint16_t)datos[0] << 8) | datos[1];
        *crudo = (int16_t)bits;
    }

    return resultado;
}

static int mpu_leer_sensibilidad_z(float *sensibilidad_z)
{
    uint8_t configuracion;
    int resultado = mpu_leer(MPU_GYRO_CONFIG, &configuracion, 1);

    if (resultado == 1) {
        static const float sensibilidades[] = {131.0f, 65.5f, 32.8f, 16.4f};
        unsigned int rango = (configuracion >> 3) & 0x03;
        *sensibilidad_z = sensibilidades[rango];
    }

    return resultado;
}

static int cmd_gyro(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: gyro\n");
        return -1;
    }

    float sensibilidad_z;
    int resultado = mpu_leer_sensibilidad_z(&sensibilidad_z);

    if (resultado != 1) {
        printf("Error I2C al leer el rango: %d\n", resultado);
        return -1;
    }

    int16_t crudo;
    resultado = mpu_leer_gyro_z(&crudo);

    if (resultado != 2) {
        printf("Error I2C al leer el giro: %d\n", resultado);
        return -1;
    }

    float velocidad_z = (float)crudo / sensibilidad_z;
    printf("Giro Z: crudo = %d, velocidad = %.3f grados/s\n", (int)crudo, (double)velocidad_z);
    return 0;
}

static int cmd_cero(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: cero\n");
        return -1;
    }

    angulo_z = 0.0f;
    ultima_muestra_gyro_us = 0;
    printf("Angulo Z reiniciado a 0 grados\n");
    return 0;
}

static int cmd_angulo(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: angulo\n");
        return -1;
    }

    printf("Angulo Z: %.3f grados\n", (double)angulo_z);
    return 0;
}

static int cmd_cal(int argc, char **argv)
{
    (void)argv;

    if (argc != 1) {
        printf("Error: uso correcto: cal\n");
        return -1;
    }
    if (sensibilidad_muestreo_z == 0.0f) {
        printf("Ejecuta wake primero\n");
        return -1;
    }
    if (calibrando) {
        printf("Calibracion en curso\n");
        return -1;
    }

    suma_cal = 0;
    muestras_cal = 0;
    calibrando = true;
    printf("Calibrando. Mantén el sensor quieto.\n");
    return 0;
}

static void tarea_gyro(void)
{
    if (sensibilidad_muestreo_z == 0.0f) {
        return;
    }

    uint64_t ahora_us = time_us_64();
    if (ahora_us < proxima_muestra_gyro_us) {
        return;
    }
    proxima_muestra_gyro_us = ahora_us + PERIODO_GYRO_US;

    int16_t crudo;
    if (mpu_leer_gyro_z(&crudo) != 2) {
        ultima_muestra_gyro_us = 0;
        return;
    }

    if (calibrando) {
        suma_cal += crudo;
        muestras_cal++;

        if (muestras_cal == MUESTRAS_CAL) {
            float promedio_crudo = (float)suma_cal / MUESTRAS_CAL;
            offset_z_dps = promedio_crudo / sensibilidad_muestreo_z;
            calibrando = false;
            printf("Calibracion completa. Offset Z: %.3f grados/s\n",(double)offset_z_dps);
        }
    }

    uint64_t intervalo_us = ahora_us - ultima_muestra_gyro_us;
    if (ultima_muestra_gyro_us != 0 && intervalo_us <= 2u * PERIODO_GYRO_US) {
        float dt_s = (float)intervalo_us / 1000000.0f;
        float velocidad_z = (float)crudo / sensibilidad_muestreo_z - offset_z_dps;
        angulo_z += velocidad_z * dt_s;
    }

    ultima_muestra_gyro_us = ahora_us;
}

// Recibir una línea sin quedarse esperando al usuario.
static bool read_line(char *buffer, size_t size)
{
    static size_t pos = 0;
    static bool demasiado_larga = false;
    static bool ignorar_lf = false;

    int c = getchar_timeout_us(0);

    if (c < 0) {
        return false;
    }

    // Ignora el LF que puede llegar después del CR en una secuencia CRLF.
    if (ignorar_lf) {
        ignorar_lf = false;
        if (c == '\n') {
            return false;
        }
    }

    // Enter: terminar el comando.
    if (c == '\r' || c == '\n') {
        ignorar_lf = c == '\r';

        if (demasiado_larga) {
            printf("\nError: comando demasiado largo\n");
            pos = 0;
            demasiado_larga = false;
            return false;
        }

        putchar('\n');
        buffer[pos] = '\0';
        pos = 0;

        return true;
    }

    // Descartar el resto de una línea que excedió el tamaño.
    if (demasiado_larga) {
        return false;
    }

    // Retroceso: borrar el último carácter.
    if (c == '\b' || c == 127) {
        if (pos > 0) {
            pos--;
            printf("\b \b");
        }

        return false;
    }

    // Guardar caracteres imprimibles.
    if (c >= 32 && c <= 126) {
        if (pos < size - 1) {
            buffer[pos++] = (char)c;
            putchar(c);
        } else {
            demasiado_larga = true;
        }
    }

    return false;
}

// Separar la línea en palabras.
static int split_line(char *line, char **argv, int max_args)
{
    int argc = 0;
    char *token = strtok(line, " \t");

    while (token != NULL) {

        if (argc >= max_args) {
            return -1;
        }

        argv[argc++] = token;
        token = strtok(NULL, " \t");
    }

    return argc;
}

// Buscar el nombre y ejecutar la función correspondiente.
static void execute_command(int argc, char **argv)
{
    if (argc == 0) {
        return;
    }

    for (size_t i = 0; i < COMMAND_COUNT; i++) {

        if (strcmp(argv[0], commands[i].nombre) == 0) {
            commands[i].comando(argc, argv);
            return;
        }
    }

    printf("Error: comando desconocido\n");
}

// Mostrar los comandos disponibles y sus descripciones.
static void show_commands(void)
{
    printf("Practica 9 - I2C\n");
    printf("Velocidad del bus: %u Hz\n", velocidad_real_i2c);
    printf("Comandos disponibles:\n");

    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        printf("  > %s - %s\n",
               commands[i].nombre,
               commands[i].descripcion);
    }
}

int main(void)
{
    stdio_init_all();
    velocidad_real_i2c = configurar_i2c();

    char line[LINE_BUFFER_SIZE];
    char *argv[MAX_ARGS];

    while (true) {

        if (read_line(line, sizeof(line))) {

            int argc = split_line(line, argv, MAX_ARGS);

            if (argc < 0) {
                printf("Error: demasiados argumentos\n");
            } else if (argc == 0) {
                // Una línea vacía indica que se presionó Enter sin escribir un comando.
                show_commands();
            } else {
                execute_command(argc, argv);
            }
            fflush(stdout);         // Asegura que la salida se muestre inmediatamente
        }

        tarea_gyro();

        tight_loop_contents();
    }
}