#include <Arduino.h>
#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- Configurações Gerais do Batmóvel ---
namespace BatmobilConfig
{
    // Pinos dos LEDs
    const int PIN_LED_FAROL_ESQUERDO = 2;
    const int PIN_LED_FAROL_DIREITO = 3;
    const int PIN_LED_LANTERNA_ESQUERDA = 4;
    const int PIN_LED_LANTERNA_DIREITA = 5;
    const int PIN_LED_TURBO = 6;
    const int PIN_LED_CABINE = 7;

    // Pinos dos Botões
    const int PIN_BOTAO_CABINE = 8;
    const int PIN_BOTAO_IGNICAO = 9;

    // Pinos de Atuadores
    const int PIN_SERVO_CABINE = 10;
    const int PIN_BUZZER = 11;

    // Pinos do Controlador do Motor (Ponte H)
    const int PIN_MOTOR_ENA = 5;  // Pino de Velocidade (PWM)
    const int PIN_MOTOR_IN1 = 12; // Pino de Direção 1
    const int PIN_MOTOR_IN2 = 13; // Pino de Direção 2

    // Pinos do Sensor Ultrassônico
    const int PIN_SENSOR_TRIG = A0; // Pino Trigger
    const int PIN_SENSOR_ECHO = A1; // Pino Echo

    // Configurações do Display LCD I2C
    const uint8_t LCD_ADDR = 0x27; // Endereço I2C do LCD
    const uint8_t LCD_COLS = 16;   // Colunas
    const uint8_t LCD_ROWS = 2;    // Linhas

    // Configurações de Tempo
    const long ATRASO_DEBOUNCE = 50;  // Tempo (ms) para evitar clique duplo
    const long TEMPO_PARA_TURBO = 10000;  // Tempo (ms) para ativar o turbo
    const long TEMPO_PARA_STEALTH = 20000; // Tempo (ms) para ativar modo furtivo

    // Configurações de Velocidade (0 a 255)
    const int VELOCIDADE_BASE = 180;
    const int VELOCIDADE_TURBO = 255;
    const int VELOCIDADE_STEALTH = 100; // Modo Furtivo

    // Configurações de Desvio de Obstáculo
    const int DISTANCIA_OBSTACULO = 20; // Distância (cm) para desviar
    const long TEMPO_MARCHA_RE = 500;   // Tempo (ms) dando ré
    const long TEMPO_GIRAR = 700;       // Tempo (ms) girando
}

// --- Classe para controlar um Botão com Debounce ---
class Botao
{
private:
    int pino;
    bool ultimoEstado;
    bool estadoAtual;
    unsigned long ultimoTempoDebounce;

public:
    Botao(int p) : pino(p), ultimoEstado(HIGH), estadoAtual(HIGH), ultimoTempoDebounce(0) {}

    void inicializar()
    {
        pinMode(pino, INPUT_PULLUP);
    }

    bool foiPressionado()
    {
        bool leitura = digitalRead(pino);
        if (leitura != ultimoEstado)
        {
            ultimoTempoDebounce = millis();
        }

        if ((millis() - ultimoTempoDebounce) > BatmobilConfig::ATRASO_DEBOUNCE)
        {
            if (leitura != estadoAtual)
            {
                estadoAtual = leitura;
                if (estadoAtual == LOW)
                {
                    return true; // Botão foi pressionado
                }
            }
        }
        ultimoEstado = leitura;
        return false; // Botão não foi pressionado
    }
};

// --- Classe para controlar os Motores DC ---
class ControladorMotor
{
private:
    int pinoEna, pinoIn1, pinoIn2;

public:
    ControladorMotor(int ena, int in1, int in2)
        : pinoEna(ena), pinoIn1(in1), pinoIn2(in2) {}

    void inicializar()
    {
        pinMode(pinoEna, OUTPUT);
        pinMode(pinoIn1, OUTPUT);
        pinMode(pinoIn2, OUTPUT);
        parar();
    }

    void definirVelocidade(int velocidade)
    {
        // Garante que a velocidade esteja entre 0 e 255
        analogWrite(pinoEna, constrain(velocidade, 0, 255));
    }

    void paraFrente()
    {
        digitalWrite(pinoIn1, HIGH);
        digitalWrite(pinoIn2, LOW);
    }

    void paraTras()
    {
        digitalWrite(pinoIn1, LOW);
        digitalWrite(pinoIn2, HIGH);
    }

    void parar()
    {
        digitalWrite(pinoIn1, LOW);
        digitalWrite(pinoIn2, LOW);
        definirVelocidade(0);
    }

    void virarEsquerda()
    {
        // Para o protótipo, virar pode ser dar ré em um lado
        // ou simplesmente girar no eixo.
        // Esta implementação faz o carro girar (marcha à ré)
        digitalWrite(pinoIn1, LOW);
        digitalWrite(pinoIn2, HIGH);
    }
};

// --- Classe para controlar todas as Luzes ---
class SistemaLuzes
{
private:
    // Array de pinos: [FarolE, FarolD, LanternaE, LanternaD, Turbo, Cabine]
    int pinos[6];
    bool modoFurtivoAtivo;

public:
    SistemaLuzes(int pFL, int pFR, int pTL, int pTR, int pTurbo, int pCabin)
        : pinos{pFL, pFR, pTL, pTR, pTurbo, pCabin}, modoFurtivoAtivo(false) {}

    void inicializar()
    {
        for (int pino : pinos)
        {
            pinMode(pino, OUTPUT);
            digitalWrite(pino, LOW);
        }
    }

    void definirFarois(bool ligado)
    {
        if (modoFurtivoAtivo) return; // Não liga no modo furtivo
        digitalWrite(pinos[0], ligado);
        digitalWrite(pinos[1], ligado);
    }

    void definirLanternas(bool ligado)
    {
        if (modoFurtivoAtivo) return;
        digitalWrite(pinos[2], ligado);
        digitalWrite(pinos[3], ligado);
    }

    void definirLuzTurbo(bool ligado)
    {
        if (modoFurtivoAtivo) return;
        digitalWrite(pinos[4], ligado);
    }

    void definirLuzCabine(bool ligado)
    {
        if (modoFurtivoAtivo) return;
        digitalWrite(pinos[5], ligado);
    }

    void definirModoFurtivo(bool ligado)
    {
        modoFurtivoAtivo = ligado;
        desligarTudo(); // Desliga todas as luzes ao entrar no modo
    }

    void desligarTudo()
    {
        for (int pino : pinos)
        {
            digitalWrite(pino, LOW);
        }
    }
};

// --- Classe para controlar a Cabine (Servo + LED) ---
class ControleCabine
{
private:
    Servo servo;
    int pinoServo;
    int pinoLed;
    bool estaAberta;

public:
    ControleCabine(int pServo, int pLed)
        : pinoServo(pServo), pinoLed(pLed), estaAberta(false) {}

    void inicializar(SistemaLuzes &luzes)
    {
        servo.attach(pinoServo);
        pinMode(pinoLed, OUTPUT); // O pino do LED da cabine é gerenciado aqui
        atualizar(luzes);
    }

    void alternar(SistemaLuzes &luzes)
    {
        estaAberta = !estaAberta;
        atualizar(luzes);
    }

    void atualizar(SistemaLuzes &luzes)
    {
        servo.write(estaAberta ? 90 : 0); // 90 graus = aberta, 0 = fechada
        luzes.definirLuzCabine(estaAberta);
    }

    bool getEstaAberta() const
    {
        return estaAberta;
    }
};

// --- Classe para controlar o Buzzer ---
class SistemaSom
{
private:
    int pinoBuzzer;

public:
    SistemaSom(int pino) : pinoBuzzer(pino) {}

    void inicializar()
    {
        pinMode(pinoBuzzer, OUTPUT);
    }

    void tocarIgnicao()
    {
        tone(pinoBuzzer, 100, 300);
        delay(350);
        tone(pinoBuzzer, 300, 500);
    }

    void tocarTurbo()
    {
        tone(pinoBuzzer, 800, 150);
        delay(160);
        tone(pinoBuzzer, 1200, 300);
    }

    void tocarMarchaRe()
    {
        tone(pinoBuzzer, 1000, 150);
    }

    void tocarBeep()
    {
        tone(pinoBuzzer, 1500, 100);
    }
};

// --- Classe para o Sensor de Obstáculo (Ultrassônico) ---
class SensorObstaculo
{
private:
    int pinoTrig, pinoEcho;
    unsigned long ultimoTempoPing;
    long distancia;

public:
    SensorObstaculo(int trig, int echo)
        : pinoTrig(trig), pinoEcho(echo), ultimoTempoPing(0), distancia(999) {}

    void inicializar()
    {
        pinMode(pinoTrig, OUTPUT);
        pinMode(pinoEcho, INPUT);
    }

    void atualizar()
    {
        // Faz uma nova leitura a cada 60ms
        if (millis() - ultimoTempoPing > 60)
        {
            digitalWrite(pinoTrig, LOW);
            delayMicroseconds(2);
            digitalWrite(pinoTrig, HIGH);
            delayMicroseconds(10);
            digitalWrite(pinoTrig, LOW);

            // Mede o tempo de retorno do pulso (em microsegundos)
            // Limita o tempo de espera para 25000 microssegundos
            long duracao = pulseIn(pinoEcho, HIGH, 25000); 

            // Calcula a distância em cm
            // (duração * velocidade_som / 2) -> (duração * 0.034 / 2)
            distancia = duracao > 0 ? (duracao * 0.034 / 2) : 999;
            ultimoTempoPing = millis();
        }
    }

    long obterDistancia() const
    {
        return distancia;
    }
};

// --- Classe para controlar o Display LCD ---
class MonitorStatus
{
private:
    LiquidCrystal_I2C lcd;

public:
    MonitorStatus(uint8_t addr, uint8_t cols, uint8_t rows)
        : lcd(addr, cols, rows) {}

    void inicializar()
    {
        lcd.init();
        lcd.backlight();
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Batmobil v1.0");
        lcd.setCursor(0, 1);
        lcd.print("Pronto.");
    }

    void imprimirStatus(const String &linha1, const String &linha2)
    {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(linha1);
        lcd.setCursor(0, 1);
        lcd.print(linha2);
    }

    void limpar()
    {
        lcd.clear();
    }
};

// --- Classe Principal do Batmóvel (Máquina de Estados) ---
class Batmobil
{
private:
    // Define os estados possíveis do carro
    enum class EstadoCarro
    {
        DESLIGADO,
        LIGADO, // Andando normal
        TURBO,
        FURTIVO,
        DESVIANDO // Desviando de obstáculo
    };

    // Define os passos da manobra de desvio
    enum class EstadoDesvio
    {
        INICIO,
        INDO_PARA_TRAS,
        VIRANDO,
        RETOMANDO
    };

    EstadoCarro estadoAtual;
    EstadoDesvio estadoDesvioAtual;
    unsigned long tempoInicioEstado; // Marca quando o estado atual começou
    unsigned long tempoPassoDesvio; // Marca o tempo de cada passo do desvio

    // Objetos que representam o hardware
    ControladorMotor motores;
    SistemaLuzes luzes;
    ControleCabine cabine;
    SistemaSom som;
    SensorObstaculo sensor;
    MonitorStatus tela;
    Botao botaoIgnicao;
    Botao botaoCabine;

public:
    Batmobil() : estadoAtual(EstadoCarro::DESLIGADO),
                 estadoDesvioAtual(EstadoDesvio::INICIO),
                 tempoInicioEstado(0),
                 tempoPassoDesvio(0),
                 motores(BatmobilConfig::PIN_MOTOR_ENA, BatmobilConfig::PIN_MOTOR_IN1, BatmobilConfig::PIN_MOTOR_IN2),
                 luzes(BatmobilConfig::PIN_LED_FAROL_ESQUERDO, BatmobilConfig::PIN_LED_FAROL_DIREITO,
                        BatmobilConfig::PIN_LED_LANTERNA_ESQUERDA, BatmobilConfig::PIN_LED_LANTERNA_DIREITA,
                        BatmobilConfig::PIN_LED_TURBO, BatmobilConfig::PIN_LED_CABINE),
                 cabine(BatmobilConfig::PIN_SERVO_CABINE, BatmobilConfig::PIN_LED_CABINE),
                 som(BatmobilConfig::PIN_BUZZER),
                 sensor(BatmobilConfig::PIN_SENSOR_TRIG, BatmobilConfig::PIN_SENSOR_ECHO),
                 tela(BatmobilConfig::LCD_ADDR, BatmobilConfig::LCD_COLS, BatmobilConfig::LCD_ROWS),
                 botaoIgnicao(BatmobilConfig::PIN_BOTAO_IGNICAO),
                 botaoCabine(BatmobilConfig::PIN_BOTAO_CABINE)
    {
    }

    // Chamado no setup()
    void inicializar()
    {
        Serial.begin(9600);
        motores.inicializar();
        luzes.inicializar();
        cabine.inicializar(luzes);
        som.inicializar();
        sensor.inicializar();
        tela.inicializar();
        botaoIgnicao.inicializar();
        botaoCabine.inicializar();
    }

    // Chamado no loop()
    void atualizar()
    {
        // 1. Sempre verifica os botões
        processarEntradas();
        // 2. Sempre atualiza a leitura do sensor
        sensor.atualizar();

        unsigned long agora = millis();
        unsigned long tempoNoEstado = agora - tempoInicioEstado;

        // 3. Executa a lógica baseada no estado atual
        switch (estadoAtual)
        {
        case EstadoCarro::DESLIGADO:
            // Não faz nada
            break;

        case EstadoCarro::LIGADO:
            // Se ficou tempo suficiente no modo LIGADO, ativa o TURBO
            if (tempoNoEstado >= BatmobilConfig::TEMPO_PARA_TURBO)
            {
                definirEstado(EstadoCarro::TURBO);
            }
            else
            {
                verificarObstaculo();
            }
            break;

        case EstadoCarro::TURBO:
            // Se ficou tempo suficiente no modo TURBO, ativa o FURTIVO
            if (tempoNoEstado >= BatmobilConfig::TEMPO_PARA_STEALTH)
            {
                definirEstado(EstadoCarro::FURTIVO);
            }
            else
            {
                verificarObstaculo();
            }
            break;

        case EstadoCarro::FURTIVO:
            verificarObstaculo();
            break;

        case EstadoCarro::DESVIANDO:
            executarManobraDesvio(agora);
            break;
        }
    }

private:
    void processarEntradas()
    {
        if (botaoIgnicao.foiPressionado())
        {
            alternarIgnicao();
        }
        if (botaoCabine.foiPressionado())
        {
            cabine.alternar(luzes);
            tela.imprimirStatus("Batmobil", cabine.getEstaAberta() ? "Cabine aberta" : "Cabine fechada");
        }
    }

    void alternarIgnicao()
    {
        if (estadoAtual == EstadoCarro::DESLIGADO)
        {
            definirEstado(EstadoCarro::LIGADO);
        }
        else
        {
            definirEstado(EstadoCarro::DESLIGADO);
        }
    }

    // Função principal que controla as transições de estado
    void definirEstado(EstadoCarro novoEstado)
    {
        if (novoEstado == estadoAtual)
            return; // Já estamos nesse estado

        estadoAtual = novoEstado;
        tempoInicioEstado = millis(); // Reseta o cronômetro do estado

        switch (estadoAtual)
        {
        case EstadoCarro::DESLIGADO:
            motores.parar();
            luzes.desligarTudo();
            luzes.definirLuzCabine(cabine.getEstaAberta()); // Mantém luz da cabine se aberta
            tela.imprimirStatus("Batmobil", "Desligado.");
            break;

        case EstadoCarro::LIGADO:
            som.tocarIgnicao();
            motores.definirVelocidade(BatmobilConfig::VELOCIDADE_BASE);
            motores.paraFrente();
            luzes.definirModoFurtivo(false); // Desativa modo furtivo
            luzes.definirFarois(true);
            luzes.definirLanternas(true);
            luzes.definirLuzTurbo(false);
            tela.imprimirStatus("Sistema ATIVO", "Velocidade base");
            break;

        case EstadoCarro::TURBO:
            som.tocarTurbo();
            motores.definirVelocidade(BatmobilConfig::VELOCIDADE_TURBO);
            motores.paraFrente();
            luzes.definirLuzTurbo(true);
            tela.imprimirStatus("TURBO ATIVADO", "");
            break;

        case EstadoCarro::FURTIVO:
            motores.definirVelocidade(BatmobilConfig::VELOCIDADE_STEALTH);
            motores.paraFrente();
            luzes.definirModoFurtivo(true); // Ativa modo furtivo (apaga luzes)
            tela.imprimirStatus("Modo Furtivo", "");
            break;

        case EstadoCarro::DESVIANDO:
            motores.parar();
            som.tocarBeep();
            tela.imprimirStatus("OBSTACULO", "Desviando...");
            estadoDesvioAtual = EstadoDesvio::INICIO;
            tempoPassoDesvio = millis();
            break;
        }
    }

    void verificarObstaculo()
    {
        if (sensor.obterDistancia() < BatmobilConfig::DISTANCIA_OBSTACULO)
        {
            definirEstado(EstadoCarro::DESVIANDO);
        }
    }

    void executarManobraDesvio(unsigned long agora)
    {
        switch (estadoDesvioAtual)
        {
        case EstadoDesvio::INICIO:
            // Começa dando ré
            motores.definirVelocidade(BatmobilConfig::VELOCIDADE_BASE);
            motores.paraTras();
            som.tocarMarchaRe();
            estadoDesvioAtual = EstadoDesvio::INDO_PARA_TRAS;
            tempoPassoDesvio = agora;
            break;

        case EstadoDesvio::INDO_PARA_TRAS:
            // Se deu ré pelo tempo suficiente
            if (agora - tempoPassoDesvio > BatmobilConfig::TEMPO_MARCHA_RE)
            {
                // Para e começa a girar
                motores.virarEsquerda();
                estadoDesvioAtual = EstadoDesvio::VIRANDO;
                tempoPassoDesvio = agora;
            }
            break;

        case EstadoDesvio::VIRANDO:
            // Se girou pelo tempo suficiente
            if (agora - tempoPassoDesvio > BatmobilConfig::TEMPO_GIRAR)
            {
                // Para o carro
                motores.parar();
                estadoDesvioAtual = EstadoDesvio::RETOMANDO;
            }
            break;

        case EstadoDesvio::RETOMANDO:
            // Volta ao estado normal de "LIGADO"
            definirEstado(EstadoCarro::LIGADO);
            break;
        }
    }
};

// --- Criação do Objeto Principal ---
Batmobil batmobil;

// --- Função de Configuração Inicial do Arduino ---
void setup()
{
    batmobil.inicializar();
}

// --- Função de Loop Principal do Arduino ---
void loop()
{
    batmobil.atualizar();
}
