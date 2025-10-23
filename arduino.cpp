```cpp
#include <Arduino.h>
#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

    namespace BatmobilConfig
{

    const int PIN_LED_FAROL_L = 2;
    const int PIN_LED_FAROL_R = 3;
    const int PIN_LED_LANTERNA_L = 4;
    const int PIN_LED_LANTERNA_R = 5;
    const int PIN_LED_TURBO = 6;
    const int PIN_LED_CABINE = 7;

    const int PIN_BOTAO_CABINE = 8;
    const int PIN_BOTAO_IGNICAO = 9;

    const int PIN_SERVO_CABINE = 10;
    const int PIN_BUZZER = 11;

    const int PIN_MOTOR_ENA = 5;
    const int PIN_MOTOR_IN1 = 12;
    const int PIN_MOTOR_IN2 = 13;

    const int PIN_SENSOR_TRIG = A0;
    const int PIN_SENSOR_ECHO = A1;

    const uint8_t LCD_ADDR = 0x27;
    const uint8_t LCD_COLS = 16;
    const uint8_t LCD_ROWS = 2;

    const long DEBOUNCE_DELAY = 50;
    const long TEMPO_PARA_TURBO = 10000;
    const long TEMPO_PARA_STEALTH = 20000;

    const int VELOCIDADE_BASE = 180;
    const int VELOCIDADE_TURBO = 255;
    const int VELOCIDADE_STEALTH = 100;

    const int DISTANCIA_OBSTACULO = 20;
    const long TEMPO_RE = 500;
    const long TEMPO_GIRAR = 700;
}

class Button
{
private:
    int pin;
    bool lastState;
    bool currentState;
    unsigned long lastDebounceTime;

public:
    Button(int p) : pin(p), lastState(HIGH), currentState(HIGH), lastDebounceTime(0) {}

    void init()
    {
        pinMode(pin, INPUT_PULLUP);
    }

    bool isPressed()
    {
        bool reading = digitalRead(pin);
        if (reading != lastState)
        {
            lastDebounceTime = millis();
        }

        if ((millis() - lastDebounceTime) > BatmobilConfig::DEBOUNCE_DELAY)
        {
            if (reading != currentState)
            {
                currentState = reading;
                if (currentState == LOW)
                {
                    return true;
                }
            }
        }
        lastState = reading;
        return false;
    }
};

class MotorController
{
private:
    int pinEna, pinIn1, pinIn2;

public:
    MotorController(int ena, int in1, int in2)
        : pinEna(ena), pinIn1(in1), pinIn2(in2) {}

    void init()
    {
        pinMode(pinEna, OUTPUT);
        pinMode(pinIn1, OUTPUT);
        pinMode(pinIn2, OUTPUT);
        stop();
    }

    void setSpeed(int speed)
    {
        analogWrite(pinEna, constrain(speed, 0, 255));
    }

    void forward()
    {
        digitalWrite(pinIn1, HIGH);
        digitalWrite(pinIn2, LOW);
    }

    void reverse()
    {
        digitalWrite(pinIn1, LOW);
        digitalWrite(pinIn2, HIGH);
    }

    void stop()
    {
        digitalWrite(pinIn1, LOW);
        digitalWrite(pinIn2, LOW);
        setSpeed(0);
    }

    void turnLeft()
    {
        digitalWrite(pinIn1, LOW);
        digitalWrite(pinIn2, HIGH);
    }
};

class LightingSystem
{
private:
    int pins[6];
    bool stealthActive;

public:
    LightingSystem(int pFL, int pFR, int pTL, int pTR, int pTurbo, int pCabin)
        : pins{pFL, pFR, pTL, pTR, pTurbo, pCabin}, stealthActive(false) {}

    void init()
    {
        for (int pin : pins)
        {
            pinMode(pin, OUTPUT);
            digitalWrite(pin, LOW);
        }
    }

    void setHeadlights(bool on)
    {
        if (stealthActive)
            return;
        digitalWrite(pins[0], on);
        digitalWrite(pins[1], on);
    }

    void setTaillights(bool on)
    {
        if (stealthActive)
            return;
        digitalWrite(pins[2], on);
        digitalWrite(pins[3], on);
    }

    void setTurboLight(bool on)
    {
        if (stealthActive)
            return;
        digitalWrite(pins[4], on);
    }

    void setCabinLight(bool on)
    {
        if (stealthActive)
            return;
        digitalWrite(pins[5], on);
    }

    void setStealthMode(bool on)
    {
        stealthActive = on;
        allOff();
    }

    void allOff()
    {
        for (int pin : pins)
        {
            digitalWrite(pin, LOW);
        }
    }
};

class CabinControl
{
private:
    Servo servo;
    int pinServo;
    int pinLed;
    bool isOpen;

public:
    CabinControl(int pServo, int pLed)
        : pinServo(pServo), pinLed(pLed), isOpen(false) {}

    void init(LightingSystem &lights)
    {
        servo.attach(pinServo);
        pinMode(pinLed, OUTPUT);
        update(lights);
    }

    void toggle(LightingSystem &lights)
    {
        isOpen = !isOpen;
        update(lights);
    }

    void update(LightingSystem &lights)
    {
        servo.write(isOpen ? 90 : 0);
        lights.setCabinLight(isOpen);
    }

    bool getIsOpen() const
    {
        return isOpen;
    }
};

class SoundSystem
{
private:
    int pinBuzzer;

public:
    SoundSystem(int pin) : pinBuzzer(pin) {}

    void init()
    {
        pinMode(pinBuzzer, OUTPUT);
    }

    void playIgnition()
    {
        tone(pinBuzzer, 100, 300);
        delay(350);
        tone(pinBuzzer, 300, 500);
    }

    void playTurbo()
    {
        tone(pinBuzzer, 800, 150);
        delay(160);
        tone(pinBuzzer, 1200, 300);
    }

    void playReverse()
    {
        tone(pinBuzzer, 1000, 150);
    }

    void playBeep()
    {
        tone(pinBuzzer, 1500, 100);
    }
};

class ObstacleSensor
{
private:
    int pinTrig, pinEcho;
    unsigned long lastPingTime;
    long distance;

public:
    ObstacleSensor(int trig, int echo)
        : pinTrig(trig), pinEcho(echo), lastPingTime(0), distance(999) {}

    void init()
    {
        pinMode(pinTrig, OUTPUT);
        pinMode(pinEcho, INPUT);
    }

    void update()
    {
        if (millis() - lastPingTime > 60)
        {
            digitalWrite(pinTrig, LOW);
            delayMicroseconds(2);
            digitalWrite(pinTrig, HIGH);
            delayMicroseconds(10);
            digitalWrite(pinTrig, LOW);

            long duration = pulseIn(pinEcho, HIGH, 25000);
            distance = duration > 0 ? (duration * 0.034 / 2) : 999;
            lastPingTime = millis();
        }
    }

    long getDistance() const
    {
        return distance;
    }
};

class StatusDisplay
{
private:
    LiquidCrystal_I2C lcd;

public:
    StatusDisplay(uint8_t addr, uint8_t cols, uint8_t rows)
        : lcd(addr, cols, rows) {}

    void init()
    {
        lcd.init();
        lcd.backlight();
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Batmobil v1.0");
        lcd.setCursor(0, 1);
        lcd.print("Pronto.");
    }

    void printStatus(const String &line1, const String &line2)
    {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(line1);
        lcd.setCursor(0, 1);
        lcd.print(line2);
    }

    void clear()
    {
        lcd.clear();
    }
};

class Batmobil
{
private:
    enum class CarState
    {
        OFF,
        RUNNING,
        TURBO,
        STEALTH,
        AVOIDING
    };
    enum class AvoidState
    {
        START,
        REVERSING,
        TURNING,
        RESUMING
    };

    CarState currentState;
    AvoidState currentAvoidState;
    unsigned long stateStartTime;
    unsigned long avoidStepTime;

    MotorController motors;
    LightingSystem lights;
    CabinControl cabin;
    SoundSystem sound;
    ObstacleSensor sensor;
    StatusDisplay display;
    Button ignitionButton;
    Button cabinButton;

public:
    Batmobil() : currentState(CarState::OFF),
                 currentAvoidState(AvoidState::START),
                 stateStartTime(0),
                 avoidStepTime(0),
                 motors(BatmobilConfig::PIN_MOTOR_ENA, BatmobilConfig::PIN_MOTOR_IN1, BatmobilConfig::PIN_MOTOR_IN2),
                 lights(BatmobilConfig::PIN_LED_FAROL_L, BatmobilConfig::PIN_LED_FAROL_R,
                        BatmobilConfig::PIN_LED_LANTERNA_L, BatmobilConfig::PIN_LED_LANTERNA_R,
                        BatmobilConfig::PIN_LED_TURBO, BatmobilConfig::PIN_LED_CABINE),
                 cabin(BatmobilConfig::PIN_SERVO_CABINE, BatmobilConfig::PIN_LED_CABINE),
                 sound(BatmobilConfig::PIN_BUZZER),
                 sensor(BatmobilConfig::PIN_SENSOR_TRIG, BatmobilConfig::PIN_SENSOR_ECHO),
                 display(BatmobilConfig::LCD_ADDR, BatmobilConfig::LCD_COLS, BatmobilConfig::LCD_ROWS),
                 ignitionButton(BatmobilConfig::PIN_BOTAO_IGNICAO),
                 cabinButton(BatmobilConfig::PIN_BOTAO_CABINE)
    {
    }

    void init()
    {
        Serial.begin(9600);
        motors.init();
        lights.init();
        cabin.init(lights);
        sound.init();
        sensor.init();
        display.init();
        ignitionButton.init();
        cabinButton.init();
    }

    void update()
    {
        handleInputs();
        sensor.update();

        unsigned long now = millis();
        unsigned long timeInState = now - stateStartTime;

        switch (currentState)
        {
        case CarState::OFF:
            break;

        case CarState::RUNNING:
            if (timeInState >= BatmobilConfig::TEMPO_PARA_TURBO)
            {
                setState(CarState::TURBO);
            }
            else
            {
                checkForObstacle();
            }
            break;

        case CarState::TURBO:
            if (timeInState >= BatmobilConfig::TEMPO_PARA_STEALTH)
            {
                setState(CarState::STEALTH);
            }
            else
            {
                checkForObstacle();
            }
            break;

        case CarState::STEALTH:
            checkForObstacle();
            break;

        case CarState::AVOIDING:
            runAvoidanceManeuver(now);
            break;
        }
    }

private:
    void handleInputs()
    {
        if (ignitionButton.isPressed())
        {
            toggleIgnition();
        }
        if (cabinButton.isPressed())
        {
            cabin.toggle(lights);
            display.printStatus("Batmobil", cabin.getIsOpen() ? "Cabine aberta" : "Cabine fechada");
        }
    }

    void toggleIgnition()
    {
        if (currentState == CarState::OFF)
        {
            setState(CarState::RUNNING);
        }
        else
        {
            setState(CarState::OFF);
        }
    }

    void setState(CarState newState)
    {
        if (newState == currentState)
            return;

        currentState = newState;
        stateStartTime = millis();

        switch (currentState)
        {
        case CarState::OFF:
            motors.stop();
            lights.allOff();
            lights.setCabinLight(cabin.getIsOpen());
            display.printStatus("Batmobil", "Desligado.");
            break;

        case CarState::RUNNING:
            sound.playIgnition();
            motors.setSpeed(BatmobilConfig::VELOCIDADE_BASE);
            motors.forward();
            lights.setStealthMode(false);
            lights.setHeadlights(true);
            lights.setTaillights(true);
            lights.setTurboLight(false);
            display.printStatus("Sistema ATIVO", "Velocidade base");
            break;

        case CarState::TURBO:
            sound.playTurbo();
            motors.setSpeed(BatmobilConfig::VELOCIDADE_TURBO);
            motors.forward();
            lights.setTurboLight(true);
            display.printStatus("TURBO ATIVADO", "");
            break;

        case CarState::STEALTH:
            motors.setSpeed(BatmobilConfig::VELOCIDADE_STEALTH);
            motors.forward();
            lights.setStealthMode(true);
            display.printStatus("Modo Furtivo", "");
            break;

        case CarState::AVOIDING:
            motors.stop();
            sound.playBeep();
            display.printStatus("OBSTACULO", "Desviando...");
            currentAvoidState = AvoidState::START;
            avoidStepTime = millis();
            break;
        }
    }

    void checkForObstacle()
    {
        if (sensor.getDistance() < BatmobilConfig::DISTANCIA_OBSTACULO)
        {
            setState(CarState::AVOIDING);
        }
    }

    void runAvoidanceManeuver(unsigned long now)
    {
        switch (currentAvoidState)
        {
        case AvoidState::START:
            motors.setSpeed(BatmobilConfig::VELOCIDADE_BASE);
            motors.reverse();
            sound.playReverse();
            currentAvoidState = AvoidState::REVERSING;
            avoidStepTime = now;
            break;

        case AvoidState::REVERSING:
            if (now - avoidStepTime > BatmobilConfig::TEMPO_RE)
            {
                motors.turnLeft();
                currentAvoidState = AvoidState::TURNING;
                avoidStepTime = now;
            }
            break;

        case AvoidState::TURNING:
            if (now - avoidStepTime > BatmobilConfig::TEMPO_GIRAR)
            {
                motors.stop();
                currentAvoidState = AvoidState::RESUMING;
            }
            break;

        case AvoidState::RESUMING:
            setState(CarState::RUNNING);
            break;
        }
    }
};

Batmobil batmobil;

void setup()
{
    batmobil.init();
}

void loop()
{
    batmobil.update();
}
