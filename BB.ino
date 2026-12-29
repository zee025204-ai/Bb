// عدّل أرقام الأرجل لتطابق توصيلك الفعلي على لوحة ESP32-S3
const int TRIG_PIN   = 5;
const int ECHO_PIN   = 18;
const int RELAY_PIN  = 4;   // موصول على رجل S في الريليه
const int BUZZER_PIN = 6;   // رجل إشارة البازر (+)

// اضبط إلى false إذا كان البازر Active (يصدر صوتاً بمجرد HIGH)
const bool BUZZER_IS_PASSIVE = true;
const int BUZZER_FREQ_HZ = 2400;

// إعدادات المسافة (سم) مع هامش أمان لمنع التشغيل والإطفاء المتكرر
const float ON_DISTANCE_CM  = 20.0;  // تشغل المضخة إذا أصبحت المسافة >= 20 سم
const float OFF_DISTANCE_CM = 10.0;  // تطفي المضخة إذا أصبحت المسافة <= 10 سم

// في أغلب وحدات 5V Relay ذات الأطراف (S, +, -) التفعيل يكون HIGH
const bool RELAY_ACTIVE_LOW = false;

// حد أقصى للتشغيل المتواصل (بالمللي ثانية) - 30 ثانية (0 لإلغائه)
const unsigned long MAX_RUN_MS = 30000;

// فترة القياس الدورية
const unsigned long MEASURE_INTERVAL_MS = 500;

bool pumpState = false;
unsigned long pumpStartMs = 0;
unsigned long lastMeasureMs = 0;

void writeRelay(bool on) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(RELAY_PIN, on ? LOW : HIGH);
  } else {
    digitalWrite(RELAY_PIN, on ? HIGH : LOW);
  }
}

void beepOnce(unsigned int durationMs) {
  if (BUZZER_IS_PASSIVE) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(BUZZER_PIN, BUZZER_FREQ_HZ, 8);
    ledcWriteTone(BUZZER_PIN, BUZZER_FREQ_HZ);
    delay(durationMs);
    ledcWriteTone(BUZZER_PIN, 0);
    ledcDetach(BUZZER_PIN);
#else
    ledcSetup(0, BUZZER_FREQ_HZ, 8);
    ledcAttachPin(BUZZER_PIN, 0);
    ledcWrite(0, 128);
    delay(durationMs);
    ledcWrite(0, 0);
    ledcDetachPin(BUZZER_PIN);
#endif
  } else {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(durationMs);
    digitalWrite(BUZZER_PIN, LOW);
  }
}

void playBeepPattern(int count, unsigned int onMs, unsigned int offMs) {
  for (int i = 0; i < count; i++) {
    beepOnce(onMs);
    if (i < count - 1) {
      delay(offMs);
    }
  }
}

void beepSystemReady() {
  beepOnce(1500);
}

void beepPumpOn() {
  playBeepPattern(3, 90, 90);
}

void beepPumpOff() {
  playBeepPattern(3, 500, 180);
}

void setPumpState(bool turnOn, const char* reason) {
  if (pumpState == turnOn) return;

  pumpState = turnOn;
  writeRelay(pumpState);

  Serial.print("تغيير حالة المضخة -> ");
  Serial.print(pumpState ? "ON" : "OFF");
  Serial.print(" (");
  Serial.print(reason);
  Serial.println(")");

  if (pumpState) {
    pumpStartMs = millis();
    beepPumpOn();
  } else {
    beepPumpOff();
  }
}

float readDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1.0;

  return (duration * 0.0343f) / 2.0f;
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pumpState = false;
  writeRelay(false);
  digitalWrite(BUZZER_PIN, LOW);

  beepSystemReady();
  Serial.println("النظام جاهز. أرسل '1' للتشغيل اليدوي أو '0' للإطفاء.");
}

void loop() {
  unsigned long now = millis();

  if (now - lastMeasureMs >= MEASURE_INTERVAL_MS) {
    lastMeasureMs = now;
    float distance = readDistanceCM();

    if (distance > 0) {
      Serial.print("المسافة: ");
      Serial.print(distance, 1);
      Serial.println(" سم");

      if (!pumpState && distance >= ON_DISTANCE_CM) {
        setPumpState(true, "المسافة بعيدة");
      } else if (pumpState && distance <= OFF_DISTANCE_CM) {
        setPumpState(false, "المسافة قريبة");
      }
    }
  }

  if (pumpState && MAX_RUN_MS > 0 && (now - pumpStartMs >= MAX_RUN_MS)) {
    setPumpState(false, "تجاوز الحد الأقصى للتشغيل");
  }

  if (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == '1') {
      setPumpState(true, "تحكم يدوي ON");
    } else if (cmd == '0') {
      setPumpState(false, "تحكم يدوي OFF");
    }
  }
}
