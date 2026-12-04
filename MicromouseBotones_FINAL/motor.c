#include "motor.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"

// Función para configurar un pin como salida y establecer su estado inicial
static void configurar_pin(uint pin){

    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    gpio_put(pin, 0);

}

//
void motor_init(void){

    // Configurar los pines del Puente H y el pin de standby deshabilitados inicialmente
    configurar_pin(STANDBY);

    configurar_pin(A_IN1);
    configurar_pin(A_IN2);
    configurar_pin(B_IN1);
    configurar_pin(B_IN2);

    // Configurar los pines de PWM para el control de velocidad de los motores
    gpio_set_function(PWM_A, GPIO_FUNC_PWM);
    gpio_set_function(PWM_B, GPIO_FUNC_PWM);

    // Configurar el slice compartido de PWM para los dos motores
    uint slice = pwm_gpio_to_slice_num(PWM_A);

    pwm_config configuracion = pwm_get_default_config();    // Obtener la configuración predeterminada del PWM

    pwm_config_set_wrap(&configuracion, PWM_TOP);   // Establecer el valor máximo del ciclo de trabajo del PWM
    pwm_config_set_clkdiv(&configuracion, 8.0f);    // Establecer el divisor de reloj del PWM para ajustar la frecuencia

    pwm_init(slice, &configuracion, true);  // Inicializar el slice de PWM con la configuración y habilitarlo

    // Inicializar los niveles de PWM en 0 para ambos motores y habilitar el pin de standby
    pwm_set_gpio_level(PWM_A, 0);
    pwm_set_gpio_level(PWM_B, 0);

    gpio_put(STANDBY, 0); // Habilitar solo al pulsar arranque
}

//
void motor_set(int8_t motor, int8_t direccion, uint16_t velocidad){

    uint8_t in1, in2, pwm_pin;

    if(motor == ENCODER_IZQUIERDO){
        in1 = A_IN1;
        in2 = A_IN2;
        pwm_pin = PWM_A;
    } else if(motor == ENCODER_DERECHO){
        in1 = B_IN1;
        in2 = B_IN2;
        pwm_pin = PWM_B;
    } else {
        return; // Motor no válido
    }

    if (velocidad > PWM_TOP) {
        velocidad = PWM_TOP; // Limitar la velocidad al valor máximo permitido
    }

    // Actualizar el PWM a cero antes de cambiar dirección
    pwm_set_gpio_level(pwm_pin,0);  // Establecer el nivel de PWM en 0 antes de cambiar la dirección

    if(direccion == ADELANTE && velocidad > 0){
        gpio_put(in1, 1);
        gpio_put(in2, 0);
    } else if(direccion == ATRAS && velocidad > 0){
        gpio_put(in1, 0);
        gpio_put(in2, 1);
    } else {
        gpio_put(in1, 0);
        gpio_put(in2, 0); // Detener el motor si la dirección no es válida
        velocidad = 0; // Asegurarse de que la velocidad sea 0 al detener el motor
    }

    pwm_set_gpio_level(pwm_pin, velocidad); // Establecer el nivel de PWM según la velocidad deseada
}

void motor_stop(int8_t motor){
    motor_set(motor, DETENIDO, 0); // Detener el motor estableciendo la dirección a DETENIDO y la velocidad a 0
}

// Función para detener ambos motores
void motores_stop(void){
    motor_stop(ENCODER_IZQUIERDO); // Detener el motor izquierdo
    motor_stop(ENCODER_DERECHO);   // Detener el motor derecho
}