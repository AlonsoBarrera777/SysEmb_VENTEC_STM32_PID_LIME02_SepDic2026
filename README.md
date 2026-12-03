# VENTEC 2.0
## Sistema inteligente de ventilación y apertura automática de ventanas con STM32 y control PID

### Descripción general

VENTEC 2.0 es un proyecto académico de desarrollo mecatrónico de la Universidad Tecnológica de Querétaro (UTEQ), cuyo objetivo es diseñar e implementar un sistema inteligente de ventilación y apertura automática de ventanas corredizas.

Esta nueva versión busca mejorar el prototipo original VENTEC mediante la migración del sistema de control basado en ESP32 hacia un microcontrolador STM32F407G-DISC1, incorporando nuevas funciones de control, monitoreo y seguridad.

El sistema contempla la integración de sensores ambientales para medir temperatura, detectar lluvia y supervisar la posición de la ventana. Asimismo, incorpora un mecanismo motorizado para realizar la apertura y el cierre automático, además de un ventilador regulable mediante PWM y un controlador PID para el control de la ventilación.

Como parte del desarrollo se plantea implementar una pantalla LCD para visualizar las variables del sistema, comunicación UART para transmitir datos hacia una computadora y el modelado y simulación del comportamiento térmico mediante MATLAB y Simulink.

El proyecto integra conocimientos de sistemas embebidos, electrónica, programación, control automático y modelado y simulación de sistemas.

### Objetivo general

Diseñar e implementar una versión académica mejorada de VENTEC basada en STM32, capaz de automatizar la apertura y el cierre de una ventana según las condiciones ambientales, incorporar un sistema de ventilación regulado mediante PID y validar su funcionamiento mediante simulación y pruebas experimentales.

### Tecnologías y herramientas

- Microcontrolador STM32F407G-DISC1.
- Programación en C mediante STM32CubeIDE.
- Sensores ambientales y de posición.
- Control de motores mediante PWM y driver L298N.
- Control PID de ventilación.
- Comunicación serial UART mediante adaptador TTL.
- Pantalla LCD 16×2 con interfaz I2C.
- MATLAB y Simulink para modelado y simulación.

### Integrantes

- Jesús Alonso Barrera Gómez.
- Mario León Mendoza.
- Hugo Fernando Vázquez Cornejo.

### Institución

Universidad Tecnológica de Querétaro (UTEQ).
