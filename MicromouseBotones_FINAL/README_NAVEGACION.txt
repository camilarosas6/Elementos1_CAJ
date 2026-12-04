Pico 2 W. GP21 inicio y GP22 paro, pulsadores a GND con pull-up interno. Paro prioritario, STBY bajo en reposo y fallo de tiempo. Nueva pulsacion de inicio requerida.
Giroscopio MPU6050 en I2C0 (SDA=GP4, SCL=GP5): se calibra ~5 s al encender (robot quieto) y se usa para los giros de 90 y 180 grados. Si no responde, los giros usan encoders.
Sensores IR: izquierdo GP2, frente GP3, derecho GP6. Pulsos y PWM estimados: calibrar. No detecta salida automaticamente. Prueba supervisada con ruedas suspendidas.
