/*
 *
 * TCS3200 calibrated classifier for ESP32-S2
 *
 * Features:
 * - Serial-based calibration
 * - Averaged readings
 * - Normalization using clear channel
 * - Optional white/black normalization
 * - Reference-based classification
 * - UNKNOWN state when confidence is low
 * - Global flags and serial diagnostics
 *
 */

#include <tcs3200.h>
#include <math.h>
#include <ESP32Servo.h>
#include <string.h>

Servo myservo1;
int servoPin1 = 5;

Servo myservo2;
int servoPin2 = 18;

// --------------------------------------------------
// Pin configuration
// --------------------------------------------------
const int PIN_S0 = 8;
const int PIN_S1 = 9;
const int PIN_S2 = 11;
const int PIN_S3 = 10;
const int PIN_OUT = 12;

// Sensor instance
tcs3200 tcs(PIN_S0, PIN_S1, PIN_S2, PIN_S3, PIN_OUT);

// --------------------------------------------------
// Global status flags
// --------------------------------------------------
bool serialReady = false;
bool sensorReady = false;

bool whiteCalibrated = false;
bool blackCalibrated = false;
bool redCalibrated = false;
bool greenCalibrated = false;
bool blueCalibrated = false;

// --------------------------------------------------
// Thresholds and timing
// --------------------------------------------------
float thresholdUnknown = 0.25f;  // Adjust experimentally
unsigned long lastSampleMs = 0;
unsigned long lastStatusMs = 0;

const unsigned long sampleIntervalMs = 400;
const unsigned long statusIntervalMs = 5000;

// --------------------------------------------------
// Data structures
// --------------------------------------------------
struct RawSample {
  float r;
  float g;
  float b;
  float c;
};

struct NormSample {
  float r;
  float g;
  float b;
};

// --------------------------------------------------
// Calibration references
// --------------------------------------------------
RawSample whiteRef = { 0, 0, 0, 0 };
RawSample blackRef = { 0, 0, 0, 0 };
RawSample redRef = { 0, 0, 0, 0 };
RawSample greenRef = { 0, 0, 0, 0 };
RawSample blueRef = { 0, 0, 0, 0 };

// --------------------------------------------------
// Function declarations
// --------------------------------------------------
RawSample readAveragedRawSample(int samples);
NormSample normalizeSample(const RawSample &in);
float colorDistance(const NormSample &a, const NormSample &b);
bool fullColorCalibrationReady();
void printRawSample(const char *label, const RawSample &s);
void printNormSample(const char *label, const NormSample &s);
void printCalibrationStatus();
void printCommands();
void handleSerialCommand(char cmd);
const char *classifyColor(const NormSample &current, float &dRed, float &dGreen, float &dBlue);

// --------------------------------------------------
// Setup
// --------------------------------------------------
void setup() {
  // Permite la asignación de todos los temporizadores
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myservo1.setPeriodHertz(50);             // servo estándar de 50 hz
  myservo1.attach(servoPin1, 1000, 2000);  // conecta el servo en el pin configurado al objeto servo
                                           // usando un min/max por defecto de 1000us y 2000us
                                           // diferentes servos pueden requerir diferentes ajustes min/max
                                           // para un barrido preciso de 0 a
  myservo2.setPeriodHertz(50);             // servo estándar de 50 hz

  myservo2.attach(servoPin2, 1000, 2000);

  Serial.begin(115200);
  delay(800);

  serialReady = true;

  Serial.println();
  Serial.println("========================================");
  Serial.println("Clasificador TCS3200 calibrado");
  Serial.println("Placa: ESP32-S2");
  Serial.println("========================================");

  sensorReady = true;

  if (sensorReady) {
    Serial.println("Estado del sensor: LISTO");

  } else {
    Serial.println("Estado del sensor: NO LISTO");
    myservo1.write(10);
    delay(2000);
  }

  printCommands();
}

// --------------------------------------------------
// Main loop
// --------------------------------------------------
void loop() {
  // -----------------------------
  // Handle incoming serial commands
  // -----------------------------
  if (Serial.available() > 0) {
    char cmd = Serial.read();

    if (cmd != '\n' && cmd != '\r') {
      handleSerialCommand(cmd);
    }
  }

  // -----------------------------
  // Sensor status monitoring
  // -----------------------------
  if (!sensorReady) {
    if (millis() - lastStatusMs >= statusIntervalMs) {
      lastStatusMs = millis();
      Serial.println("[WARN] Sensor no listo. Reintentando estado logico...");
      sensorReady = true;
      Serial.print("[INFO] Estado del sensor ahora: ");
      Serial.println(sensorReady ? "LISTO" : "NO LISTO");
    }

    delay(50);
  } else {
    // -----------------------------
    // Periodic classification
    // -----------------------------
    if (millis() - lastSampleMs >= sampleIntervalMs) {
      lastSampleMs = millis();

      RawSample currentRaw = readAveragedRawSample(8);
      NormSample currentNorm = normalizeSample(currentRaw);

      float dRed = 0.0f;
      float dGreen = 0.0f;
      float dBlue = 0.0f;

      const char *detected = classifyColor(currentNorm, dRed, dGreen, dBlue);

      Serial.print("RAW  -> ");
      Serial.print("R=");
      Serial.print(currentRaw.r, 2);
      Serial.print(" G=");
      Serial.print(currentRaw.g, 2);
      Serial.print(" B=");
      Serial.print(currentRaw.b, 2);
      Serial.print(" C=");
      Serial.print(currentRaw.c, 2);
      Serial.print("    ");

      Serial.print("NORM -> ");
      Serial.print("Rn=");
      Serial.print(currentNorm.r, 4);
      Serial.print(" Gn=");
      Serial.print(currentNorm.g, 4);
      Serial.print(" Bn=");
      Serial.print(currentNorm.b, 4);
      Serial.print("    ");

      Serial.print("CLASS -> ");
      Serial.print(detected);
      if (strcmp(detected, "RED") == 0) {
        myservo2.write(10);
        Serial.println(" ROJO detectado");

        myservo1.write(170);  //le dice al servo llega al algulos 5
        delay(3000);
      }
      if (strcmp(detected, "GREEN") == 0) {

        myservo2.write(90);

        Serial.println(" VERDE detectado");
        myservo1.write(170);  //le dice al servo llega al algulos 5
        delay(3000);
      }
      if (strcmp(detected, "BLUE") == 0) {
        myservo2.write(170);
        Serial.println(" AZUL detectado");
        myservo1.write(170);  //le dice al servo llega al algulos 5
        delay(3000);
      }
      if (strcmp(detected, "UNKNOWN") == 0) {
        myservo2.write(90);
        Serial.println(" esperando deteccion");
        delay(2000);
      }

      if (fullColorCalibrationReady()) {
        Serial.print("    D[R,G,B]=");
        Serial.print(dRed, 4);
        Serial.print(", ");
        Serial.print(dGreen, 4);
        Serial.print(", ");
        Serial.print(dBlue, 4);
        Serial.print("    Calibracion lista");
        myservo1.write(10);  //le dice al servo llega al algulos 5

      } else {
        Serial.print("    Esperando calibracion...");
        myservo1.write(10);  //le dice al servo llega al algulos 5
        //delay(3000);
      }

      Serial.println();
    }
  }
}

// --------------------------------------------------
// Read averaged raw sample
// --------------------------------------------------
RawSample readAveragedRawSample(int samples) {
  RawSample s = { 0, 0, 0, 0 };

  if (samples <= 0) {
    samples = 1;
  }

  for (int i = 0; i < samples; i++) {
    s.r += tcs.colorRead('r');
    s.g += tcs.colorRead('g');
    s.b += tcs.colorRead('b');
    s.c += tcs.colorRead('c');
    delay(20);
  }

  s.r /= samples;
  s.g /= samples;
  s.b /= samples;
  s.c /= samples;

  return s;
}

// --------------------------------------------------
// Normalize sample
// --------------------------------------------------
NormSample normalizeSample(const RawSample &in) {
  NormSample out = { 0, 0, 0 };

  float clearValue = in.c;
  if (clearValue < 1.0f) {
    clearValue = 1.0f;
  }

  // Ratio against clear channel
  float rr = in.r / clearValue;
  float gg = in.g / clearValue;
  float bb = in.b / clearValue;

  // Inversion because lower measured values often
  // correspond to stronger reflected color in this setup
  rr = 1.0f / max(rr, 0.0001f);
  gg = 1.0f / max(gg, 0.0001f);
  bb = 1.0f / max(bb, 0.0001f);

  // Optional normalization using white and black references
  if (whiteCalibrated && blackCalibrated) {
    float wr = whiteRef.r / max(whiteRef.c, 1.0f);
    float wg = whiteRef.g / max(whiteRef.c, 1.0f);
    float wb = whiteRef.b / max(whiteRef.c, 1.0f);

    float kr = blackRef.r / max(blackRef.c, 1.0f);
    float kg = blackRef.g / max(blackRef.c, 1.0f);
    float kb = blackRef.b / max(blackRef.c, 1.0f);

    wr = 1.0f / max(wr, 0.0001f);
    wg = 1.0f / max(wg, 0.0001f);
    wb = 1.0f / max(wb, 0.0001f);

    kr = 1.0f / max(kr, 0.0001f);
    kg = 1.0f / max(kg, 0.0001f);
    kb = 1.0f / max(kb, 0.0001f);

    if (fabs(wr - kr) > 0.0001f) {
      rr = (rr - kr) / (wr - kr);
    }

    if (fabs(wg - kg) > 0.0001f) {
      gg = (gg - kg) / (wg - kg);
    }

    if (fabs(wb - kb) > 0.0001f) {
      bb = (bb - kb) / (wb - kb);
    }
  }

  // Clamp values to a reasonable range
  if (rr < 0.0f) rr = 0.0f;
  if (gg < 0.0f) gg = 0.0f;
  if (bb < 0.0f) bb = 0.0f;

  if (rr > 2.0f) rr = 2.0f;
  if (gg > 2.0f) gg = 2.0f;
  if (bb > 2.0f) bb = 2.0f;

  out.r = rr;
  out.g = gg;
  out.b = bb;

  return out;
}

// --------------------------------------------------
// Euclidean distance in normalized space
// --------------------------------------------------
float colorDistance(const NormSample &a, const NormSample &b) {
  float dr = a.r - b.r;
  float dg = a.g - b.g;
  float db = a.b - b.b;

  return sqrtf(dr * dr + dg * dg + db * db);
}

// --------------------------------------------------
// Check if RGB references are complete
// --------------------------------------------------
bool fullColorCalibrationReady() {
  return redCalibrated && greenCalibrated && blueCalibrated;
}

// --------------------------------------------------
// Print helpers
// --------------------------------------------------
void printRawSample(const char *label, const RawSample &s) {
  Serial.print(label);
  Serial.print(" -> ");
  Serial.print("R=");
  Serial.print(s.r, 2);
  Serial.print(" G=");
  Serial.print(s.g, 2);
  Serial.print(" B=");
  Serial.print(s.b, 2);
  Serial.print(" C=");
  Serial.println(s.c, 2);
}

void printNormSample(const char *label, const NormSample &s) {
  Serial.print(label);
  Serial.print(" -> ");
  Serial.print("Rn=");
  Serial.print(s.r, 4);
  Serial.print(" Gn=");
  Serial.print(s.g, 4);
  Serial.print(" Bn=");
  Serial.println(s.b, 4);
}

void printCommands() {
  Serial.println();
  Serial.println("Comandos:");
  Serial.println("  w = capturar referencia blanca");
  Serial.println("  k = capturar referencia negra");
  Serial.println("  r = capturar referencia roja");
  Serial.println("  g = capturar referencia verde");
  Serial.println("  b = capturar referencia azul");
  Serial.println("  p = mostrar estado de calibracion");
  Serial.println("  t = mostrar umbral actual de UNKNOWN");
  Serial.println();
  Serial.println("Orden recomendado: w -> k -> r -> g -> b");
  Serial.println();
}

void printCalibrationStatus() {
  Serial.println();
  Serial.println("=========== Estado de calibracion ===========");
  Serial.print("Serial listo: ");
  Serial.println(serialReady ? "SI" : "NO");

  Serial.print("Sensor listo: ");
  Serial.println(sensorReady ? "SI" : "NO");

  Serial.print("Blanco calibrado: ");
  Serial.println(whiteCalibrated ? "SI" : "NO");

  Serial.print("Negro calibrado: ");
  Serial.println(blackCalibrated ? "SI" : "NO");

  Serial.print("Rojo calibrado: ");
  Serial.println(redCalibrated ? "SI" : "NO");

  Serial.print("Verde calibrado: ");
  Serial.println(greenCalibrated ? "SI" : "NO");

  Serial.print("Azul calibrado: ");
  Serial.println(blueCalibrated ? "SI" : "NO");

  Serial.print("Umbral UNKNOWN: ");
  Serial.println(thresholdUnknown, 4);

  if (whiteCalibrated) {
    printRawSample("Blanco raw", whiteRef);
    printNormSample("Blanco norm", normalizeSample(whiteRef));
  }

  if (blackCalibrated) {
    printRawSample("Negro raw", blackRef);
    printNormSample("Negro norm", normalizeSample(blackRef));
  }

  if (redCalibrated) {
    printRawSample("Rojo raw", redRef);
    printNormSample("Rojo norm", normalizeSample(redRef));
  }

  if (greenCalibrated) {
    printRawSample("Verde raw", greenRef);
    printNormSample("Verde norm", normalizeSample(greenRef));
  }

  if (blueCalibrated) {
    printRawSample("Azul raw", blueRef);
    printNormSample("Azul norm", normalizeSample(blueRef));
  }

  Serial.println("==========================================");
  Serial.println();
}

// --------------------------------------------------
// Handle serial calibration commands
// --------------------------------------------------
void handleSerialCommand(char cmd) {
  RawSample captured;

  switch (cmd) {
    case 'w':
      Serial.println("[CAL] Capturando referencia BLANCA...");
      captured = readAveragedRawSample(15);
      whiteRef = captured;
      whiteCalibrated = true;
      printRawSample("Blanco capturado", whiteRef);
      printNormSample("Blanco normalizado", normalizeSample(whiteRef));
      myservo1.write(170);  //le dice al servo llega al algulos 5
      delay(3000);
      break;

    case 'k':
      Serial.println("[CAL] Capturando referencia NEGRA...");
      captured = readAveragedRawSample(15);
      blackRef = captured;
      blackCalibrated = true;
      printRawSample("Negro capturado", blackRef);
      printNormSample("Negro normalizado", normalizeSample(blackRef));
      myservo1.write(170);  //le dice al servo llega al algulos 5
      delay(3000);
      break;

    case 'r':
      Serial.println("[CAL] Capturando referencia ROJA...");
      captured = readAveragedRawSample(15);
      redRef = captured;
      redCalibrated = true;
      printRawSample("Rojo capturado", redRef);
      printNormSample("Rojo normalizado", normalizeSample(redRef));
      myservo1.write(170);  //le dice al servo llega al algulos 5
      delay(3000);
      break;

    case 'g':
      Serial.println("[CAL] Capturando referencia VERDE...");
      captured = readAveragedRawSample(15);
      greenRef = captured;
      greenCalibrated = true;
      printRawSample("Verde capturado", greenRef);
      printNormSample("Verde normalizado", normalizeSample(greenRef));
      myservo1.write(170);  //le dice al servo llega al algulos 5
      delay(3000);
      break;

    case 'b':
      Serial.println("[CAL] Capturando referencia AZUL...");
      captured = readAveragedRawSample(15);
      blueRef = captured;
      blueCalibrated = true;
      printRawSample("Azul capturado", blueRef);
      printNormSample("Azul normalizado", normalizeSample(blueRef));
      myservo1.write(170);  //le dice al servo llega al algulos 5
      delay(3000);
      break;

    case 'p':
      printCalibrationStatus();
      break;

    case 't':
      Serial.print("[INFO] Umbral UNKNOWN = ");
      Serial.println(thresholdUnknown, 4);
      break;

    default:
      Serial.print("[WARN] Comando desconocido: ");
      Serial.println(cmd);
      printCommands();
      break;
  }
}

// --------------------------------------------------
// Classification logic
// --------------------------------------------------
const char *classifyColor(const NormSample &current, float &dRed, float &dGreen, float &dBlue) {
  if (!fullColorCalibrationReady()) {
    dRed = -1.0f;
    dGreen = -1.0f;
    dBlue = -1.0f;
    return "NOT_CALIBRATED";
  }

  NormSample redNorm = normalizeSample(redRef);
  NormSample greenNorm = normalizeSample(greenRef);
  NormSample blueNorm = normalizeSample(blueRef);

  dRed = colorDistance(current, redNorm);
  dGreen = colorDistance(current, greenNorm);
  dBlue = colorDistance(current, blueNorm);

  float bestDistance = dRed;
  const char *bestLabel = "RED";

  if (dGreen < bestDistance) {
    bestDistance = dGreen;
    bestLabel = "GREEN";
  }

  if (dBlue < bestDistance) {
    bestDistance = dBlue;
    bestLabel = "BLUE";
  }

  if (bestDistance > thresholdUnknown) {
    return "UNKNOWN";
  }

  return bestLabel;
}
