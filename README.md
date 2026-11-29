# TCS3200 RGB classifier for ESP32-S2

Este proyecto es un sketch de Arduino para leer un sensor de color TCS3200 con un ESP32-S2, calibrar referencias de color desde el monitor serial y mover dos servos segun el color detectado.

## Hardware usado

- ESP32-S2.
- Sensor de color TCS3200.
- Dos servos controlados con la libreria `ESP32Servo`.

## Pines

| Funcion | Pin |
| --- | --- |
| TCS3200 S0 | 8 |
| TCS3200 S1 | 9 |
| TCS3200 S2 | 11 |
| TCS3200 S3 | 10 |
| TCS3200 OUT | 12 |
| Servo 1 | 5 |
| Servo 2 | 18 |

## Librerias

El sketch usa estas librerias:

- `tcs3200`
- `ESP32Servo`
- `math.h`
- `string.h`

## Como funciona

1. Inicia el puerto serial a `115200`.
2. Configura los servos a 50 Hz.
3. Lee el sensor TCS3200 tomando varias muestras y promediandolas.
4. Normaliza los valores RGB usando el canal claro `C`.
5. Permite guardar referencias de calibracion para blanco, negro, rojo, verde y azul.
6. Compara cada lectura actual contra las referencias calibradas.
7. Clasifica el color como `RED`, `GREEN`, `BLUE`, `UNKNOWN` o `NOT_CALIBRATED`.
8. Mueve los servos segun el color detectado.

## Comandos seriales

Abrir el monitor serial a `115200` baudios y enviar:

| Comando | Accion |
| --- | --- |
| `w` | Captura referencia blanca |
| `k` | Captura referencia negra |
| `r` | Captura referencia roja |
| `g` | Captura referencia verde |
| `b` | Captura referencia azul |
| `p` | Muestra el estado de calibracion |
| `t` | Muestra el umbral para `UNKNOWN` |

Orden recomendado de calibracion:

```text
w -> k -> r -> g -> b
```

## Salida esperada

Durante la ejecucion el monitor serial muestra:

- Valores crudos: `R`, `G`, `B`, `C`.
- Valores normalizados: `Rn`, `Gn`, `Bn`.
- Clase detectada.
- Distancias contra rojo, verde y azul cuando la calibracion esta lista.

Ejemplo:

```text
RAW  -> R=10.00 G=20.00 B=30.00 C=40.00    NORM -> Rn=1.2345 Gn=0.9876 Bn=0.5432    CLASS -> RED ROJO detectado
```

## Ajustes importantes

El umbral `thresholdUnknown` controla que tan estricta es la deteccion:

```cpp
float thresholdUnknown = 0.25f;
```

Si detecta `UNKNOWN` con demasiada frecuencia, se puede subir el valor. Si confunde colores distintos, se puede bajar.

## Notas

- La calibracion no se guarda en memoria permanente. Al reiniciar la placa hay que calibrar otra vez.
- Los `delay()` bloquean temporalmente la lectura del sensor y del monitor serial mientras los servos se mueven.
- El estado `sensorReady` es logico: el sketch no hace una prueba fisica real para confirmar que el sensor esta conectado.


## Licenciamiento propuesto — en revisión

El esquema descrito en
[`LICENCIAMIENTO_PROPUESTO.md`](LICENCIAMIENTO_PROPUESTO.md) es una **propuesta
en revisión**. Todavía no constituye una política institucional aprobada ni una
concesión definitiva de licencia. Debe ser validado por las unidades jurídica
y de transferencia tecnológica de la Universidad del Desarrollo antes de su
adopción.

Mientras esa revisión no termine, no debe asumirse que los logos, marcas,
código, documentación o datos de este repositorio pueden reutilizarse bajo las
licencias propuestas.

**Aviso de uso:** los diseños, prototipos, software y firmware de este proyecto
se proporcionan tal como están y sin garantía, conforme a la licencia
aplicable. Su publicación no constituye certificación de seguridad,
rendimiento ni idoneidad para un uso particular. Quien fabrique, modifique,
integre u opere estos materiales fuera de una actividad expresamente
supervisada por C+/UDD debe realizar su propia evaluación técnica, de
seguridad y regulatoria. Este aviso no agrega restricciones a los derechos
concedidos por la licencia abierta.
