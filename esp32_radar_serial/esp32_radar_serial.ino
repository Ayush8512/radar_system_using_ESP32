#include <ESP32Servo.h>

Servo myServo;

// ESP32 DevKit v1 Safe GPIO Pins (DO NOT use GPIO 6-11 on ESP32!)
const int SERVO_PIN = 13;
const int TRIG_PIN  = 14;
const int ECHO_PIN  = 27;

long duration;
int distance;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  myServo.setPeriodHertz(50);
  myServo.attach(SERVO_PIN, 500, 2400);
  myServo.write(0);
  delay(1000);
}

int getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  duration = pulseIn(ECHO_PIN, HIGH, 25000UL);
  if (duration == 0) return 0;
  return (int)(duration * 0.0343 / 2.0);
}

void scanAngle(int angle) {
  myServo.write(angle);
  delay(80);

  distance = getDistance();

  Serial.print(angle);
  Serial.print(",");
  Serial.print(distance);
  Serial.println(".");
}

void loop() {
  for (int angle = 0; angle <= 180; angle += 2) {
    scanAngle(angle);
  }
  delay(200);
  for (int angle = 180; angle >= 0; angle -= 2) {
    scanAngle(angle);
  }
  delay(200);
}
