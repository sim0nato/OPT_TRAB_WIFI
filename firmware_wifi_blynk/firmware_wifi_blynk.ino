// HENRIQUE EDUARDO SIMONATO - 2221101008
// Monitoramento de temperatura usando Wi-Fi e ESP32 (Blynk)
// LINK WOKWI: https://wokwi.com/projects/468736218316307457

#include "secrets.h"


#define BLYNK_PRINT Serial

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// PINOS

#define DHTPIN 18
#define DHTTYPE DHT22

#define LED_VERMELHO 25
#define LED_VERDE    14

#define BTN1 26
#define BTN2 27

#define SW1 34
#define SW2 35
#define SW3 32
#define SW4 33

#define RGB_R 17   // TX2
#define RGB_G 16   // RX2
#define RGB_B 4

// PINOS VIRTUAIS

#define VPIN_TEMP_C               V0
#define VPIN_TEMP_F               V1
#define VPIN_UMIDADE              V2
#define VPIN_RSSI                 V3
#define VPIN_LED1                 V4
#define VPIN_LED2                 V5
#define VPIN_RGB_R                V10
#define VPIN_RGB_G                V11
#define VPIN_RGB_B                V12
#define VPIN_RESET_MINMAX         V7
#define VPIN_BLOQUEIO_SW1         V8
#define VPIN_TEMP_SW4             V9
#define VPIN_STATUS_WIFI          V6
#define VPIN_CONTADOR_TELEMETRIA V13

// LCD

LiquidCrystal_I2C lcd(0x27, 16, 2);

// DHT

DHT dht(DHTPIN, DHTTYPE);

// TELAS

enum TelaLCD {
  TELA_CELSIUS = 0,
  TELA_FAHRENHEIT,
  TELA_TEMP_HIST_C,
  TELA_TEMP_HIST_F,
  TELA_UMID_HIST,
  TELA_STATUS
};

TelaLCD telaAtual = TELA_CELSIUS;

// SENSOR

float tempAtual = 0;
float umidAtual = 0;

float tempMin = 999;
float tempMax = -999;

float umidMin = 999;
float umidMax = -999;

// HISTÓRICO PARA O GRÁFICO (60 minutos)

#define HISTORICO_TAMANHO 60
float historicoTemp[HISTORICO_TAMANHO];
float historicoUmid[HISTORICO_TAMANHO];
int historicoIndice = 0;
int historicoContagem = 0;

unsigned long ultimoMinuto = 0;
const unsigned long INTERVALO_MINUTO = 60000; // 60s

float somaTempMinuto = 0;
float somaUmidMinuto = 0;
int amostrasMinuto = 0;

// BOTÕES

bool estadoBaseBTN1 = HIGH;
bool estadoBaseBTN2 = HIGH;
bool ultimoEstadoBTN1 = false;
bool ultimoEstadoBTN2 = false;

unsigned long inicioPressionamentoBTN1 = 0;
bool BTN1Pressionado = false;
bool cliqueLongoRegistrado = false;
const unsigned long TEMPO_CLIQUE_LONGO = 3000;

bool modoAutomatico = false;
bool exibirMensagemModo = false;
unsigned long inicioMensagemModo = 0;
const unsigned long TEMPO_MENSAGEM_MODO = 1000;

// LCD

unsigned long ultimoLCD = 0;
const unsigned long INTERVALO_LCD = 2500;

// RGB

int valorR = 0;
int valorG = 0;
int valorB = 0;

// LEDS SIMPLES

bool led1Ligado = false;
bool led2Ligado = false;

// WI-FI / BLYNK - MÁQUINA DE ESTADOS 
// Conforme especificacao 4.1: INICIALIZANDO -> CONECTANDO -> CONECTADO -> RECONECTANDO

enum EstadoConexao {
  WIFI_INICIALIZANDO,
  WIFI_CONECTANDO,
  WIFI_CONECTADO,
  WIFI_RECONECTANDO
};

EstadoConexao estadoWifi = WIFI_INICIALIZANDO;
unsigned long inicioTentativaConexao = 0;
const unsigned long TIMEOUT_CONEXAO = 15000; // 15s para considerar falha e tentar de novo
unsigned long ultimaTentativaReconexao = 0;
const unsigned long INTERVALO_RECONEXAO = 5000; // tenta reconectar a cada 5s

bool blynkConectado = false;
int rssiWifi = 0;

// Telemetria
unsigned long ultimoEnvioTelemetria = 0;
const unsigned long INTERVALO_TELEMETRIA = 5000;

unsigned long ultimoEnvioRSSI = 0;
const unsigned long INTERVALO_ENVIO_RSSI = 7000;

// Contador de atualizações de telemetria por minuto (equivalente ao contador BLE)
uint32_t contadorTelemetriaAtual = 0;
uint32_t contadorTelemetriaUltimoMinuto = 0;
unsigned long ultimoResetContador = 0;

// LED 1 (Vermelho) - comando do app/dashboard
BLYNK_WRITE(VPIN_LED1) {
  bool sw1 = digitalRead(SW1);
  if (sw1) {
    // Switch 1 em modo local: ignora comando remoto
    Serial.println("Comando LED1 do Blynk ignorado (SW1 em modo local).");
    return;
  }
  led1Ligado = param.asInt();
  Serial.print("LED1 via Blynk -> ");
  Serial.println(led1Ligado);
}

// LED 2 (Verde) - comando do app/dashboard
BLYNK_WRITE(VPIN_LED2) {
  bool sw1 = digitalRead(SW1);
  if (sw1) {
    Serial.println("Comando LED2 do Blynk ignorado (SW1 em modo local).");
    return;
  }
  led2Ligado = param.asInt();
  Serial.print("LED2 via Blynk -> ");
  Serial.println(led2Ligado);
}

// Slider R
BLYNK_WRITE(VPIN_RGB_R) {
  bool sw1 = digitalRead(SW1);
  if (sw1) return;
  valorR = param.asInt();
}

// Slider G
BLYNK_WRITE(VPIN_RGB_G) {
  bool sw1 = digitalRead(SW1);
  if (sw1) return;
  valorG = param.asInt();
}

// Slider B
BLYNK_WRITE(VPIN_RGB_B) {
  bool sw1 = digitalRead(SW1);
  if (sw1) return;
  valorB = param.asInt();
  if (valorR == 0 && valorG == 0 && valorB == 0) {
    Serial.println("RGB desligado via Blynk.");
  }
}

// Botão de reset de min/max (Button widget, modo Push)
BLYNK_WRITE(VPIN_RESET_MINMAX) {
  int valor = param.asInt();
  if (valor == 1) {
    tempMin = tempAtual;
    tempMax = tempAtual;
    umidMin = umidAtual;
    umidMax = umidAtual;
    Serial.println("Reset min/max recebido via Blynk.");
  }
}

// Sincroniza estado
BLYNK_CONNECTED() {
  blynkConectado = true;
  Serial.println("Blynk conectado! Sincronizando estado...");
  Blynk.syncVirtual(VPIN_LED1, VPIN_LED2);
}

void atualizarHistorico() {

  if (tempAtual < tempMin) tempMin = tempAtual;
  if (tempAtual > tempMax) tempMax = tempAtual;

  if (umidAtual < umidMin) umidMin = umidAtual;
  if (umidAtual > umidMax) umidMax = umidAtual;

  somaTempMinuto += tempAtual;
  somaUmidMinuto += umidAtual;
  amostrasMinuto++;
}

void registrarMediaMinuto() {

  if (amostrasMinuto == 0) return;

  float mediaTemp = somaTempMinuto / amostrasMinuto;
  float mediaUmid = somaUmidMinuto / amostrasMinuto;

  historicoTemp[historicoIndice] = mediaTemp;
  historicoUmid[historicoIndice] = mediaUmid;

  historicoIndice = (historicoIndice + 1) % HISTORICO_TAMANHO;

  if (historicoContagem < HISTORICO_TAMANHO) {
    historicoContagem++;
  }

  somaTempMinuto = 0;
  somaUmidMinuto = 0;
  amostrasMinuto = 0;
}

void atualizarRGB() {

  analogWrite(RGB_R, 255 - valorR);
  analogWrite(RGB_G, 255 - valorG);
  analogWrite(RGB_B, 255 - valorB);
}

void atualizarLedsSimples() {

  bool sw1 = digitalRead(SW1);
  bool sw2 = digitalRead(SW2);
  bool sw3 = digitalRead(SW3);

  static bool ultimoLed1Enviado = false;
  static bool ultimoLed2Enviado = false;
  static bool primeiraExecucao = true;

  if (sw1) {
    // Modo local: SW2/SW3 controlam os LEDs
    led1Ligado = sw2;
    led2Ligado = sw3;
  }

  digitalWrite(LED_VERMELHO, led1Ligado);
  digitalWrite(LED_VERDE, led2Ligado);

  if (blynkConectado &&
      (led1Ligado != ultimoLed1Enviado || led2Ligado != ultimoLed2Enviado || primeiraExecucao)) {

    Blynk.virtualWrite(VPIN_LED1, led1Ligado ? 1 : 0);
    Blynk.virtualWrite(VPIN_LED2, led2Ligado ? 1 : 0);

    ultimoLed1Enviado = led1Ligado;
    ultimoLed2Enviado = led2Ligado;
    primeiraExecucao = false;
  }
}


void mostrarTela() {

  if (exibirMensagemModo && millis() - inicioMensagemModo < TEMPO_MENSAGEM_MODO) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(modoAutomatico ? "Modo: Auto" : "Modo: Manual");
    lcd.setCursor(0, 1);
    lcd.print(modoAutomatico ? "Atualiza 2.5s" : "Clique p/ trocar");
    return;
  }

  exibirMensagemModo = false;
  lcd.clear();

  float tempF = (tempAtual * 9.0 / 5.0) + 32.0;

  switch (telaAtual) {

    case TELA_CELSIUS:
      lcd.setCursor(0,0);
      lcd.print("Temp:");
      lcd.print(tempAtual,1);
      lcd.print((char)223);
      lcd.print("C");
      lcd.setCursor(0,1);
      lcd.print("Umid:");
      lcd.print(umidAtual,1);
      lcd.print("%");
      break;

    case TELA_FAHRENHEIT:
      lcd.setCursor(0,0);
      lcd.print("Temp:");
      lcd.print(tempF,1);
      lcd.print((char)223);
      lcd.print("F");
      lcd.setCursor(0,1);
      lcd.print("Umid:");
      lcd.print(umidAtual,1);
      lcd.print("%");
      break;

    case TELA_TEMP_HIST_C:
      lcd.setCursor(0,0);
      lcd.print("TMin:");
      lcd.print(tempMin,1);
      lcd.print((char)223);
      lcd.print("C");
      lcd.setCursor(0,1);
      lcd.print("TMax:");
      lcd.print(tempMax,1);
      lcd.print((char)223);
      lcd.print("C");
      break;

    case TELA_TEMP_HIST_F:
    {
      float tempMinF = (tempMin * 9.0 / 5.0) + 32.0;
      float tempMaxF = (tempMax * 9.0 / 5.0) + 32.0;

      lcd.setCursor(0,0);
      lcd.print("TMin:");
      lcd.print(tempMinF,1);
      lcd.print((char)223);
      lcd.print("F");
      lcd.setCursor(0,1);
      lcd.print("TMax:");
      lcd.print(tempMaxF,1);
      lcd.print((char)223);
      lcd.print("F");
      break;
    }

    case TELA_UMID_HIST:
      lcd.setCursor(0,0);
      lcd.print("UMin:");
      lcd.print(umidMin,1);
      lcd.print("%");
      lcd.setCursor(0,1);
      lcd.print("UMax:");
      lcd.print(umidMax,1);
      lcd.print("%");
      break;

    case TELA_STATUS:
      lcd.setCursor(0,0);
      lcd.print("WiFi:");
      switch (estadoWifi) {
        case WIFI_INICIALIZANDO: lcd.print("Iniciando"); break;
        case WIFI_CONECTANDO:    lcd.print("Conectando"); break;
        case WIFI_CONECTADO:     lcd.print("Conectado"); break;
        case WIFI_RECONECTANDO:  lcd.print("Reconect."); break;
      }

      lcd.setCursor(0,1);
      lcd.print("Blynk:");
      if (estadoWifi == WIFI_CONECTADO) {
        lcd.print(blynkConectado ? "Conectado" : "Desconect.");
      } else {
        lcd.print("----");
      }
      break;
  }
}

// MÁQUINA DE ESTADOS DE CONEXÃO WI-FI

void atualizarConexaoWifi() {

  switch (estadoWifi) {

    case WIFI_INICIALIZANDO:
      Serial.println("[WiFi] Iniciando conexao...");
      WiFi.mode(WIFI_STA);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      inicioTentativaConexao = millis();
      estadoWifi = WIFI_CONECTANDO;
      break;

    case WIFI_CONECTANDO:
      if (WiFi.status() == WL_CONNECTED) {
        Serial.print("[WiFi] Conectado!");
        Serial.println(WiFi.localIP());
        estadoWifi = WIFI_CONECTADO;
        Blynk.config(BLYNK_AUTH_TOKEN);
      } else if (millis() - inicioTentativaConexao > TIMEOUT_CONEXAO) {
        Serial.println("[WiFi] Timeout ao conectar. Tentando novamente...");
        estadoWifi = WIFI_RECONECTANDO;
        ultimaTentativaReconexao = millis();
      }
      break;

    case WIFI_CONECTADO:
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Conexao perdida! Iniciando reconexao...");
        blynkConectado = false;
        estadoWifi = WIFI_RECONECTANDO;
        ultimaTentativaReconexao = millis();
      } else {
        Blynk.run();
        blynkConectado = Blynk.connected();
      }
      break;

    case WIFI_RECONECTANDO:
      if (millis() - ultimaTentativaReconexao >= INTERVALO_RECONEXAO) {
        Serial.println("[WiFi] Tentando reconectar...");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        inicioTentativaConexao = millis();
        estadoWifi = WIFI_CONECTANDO;
      }
      break;
  }
}

// ENVIO DE TELEMETRIA (especificação 4.2)

void enviarTelemetria() {

  if (!blynkConectado) return;

  float tempF = (tempAtual * 9.0 / 5.0) + 32.0;
  bool sw4 = digitalRead(SW4);

  // Envia sempre os dois valores absolutos (para os labels)
  Blynk.virtualWrite(VPIN_TEMP_C, tempAtual);
  Blynk.virtualWrite(VPIN_TEMP_F, tempF);
  Blynk.virtualWrite(VPIN_UMIDADE, umidAtual);

  Blynk.virtualWrite(VPIN_TEMP_SW4, sw4 ? tempF : tempAtual);

  contadorTelemetriaAtual++;
}

void enviarRSSI() {

  if (!blynkConectado) return;
  if (WiFi.status() != WL_CONNECTED) return;

  rssiWifi = WiFi.RSSI();
  Blynk.virtualWrite(VPIN_RSSI, rssiWifi);
}

void enviarBloqueioSW1() {

  static bool ultimoEnviado = false;
  bool sw1 = digitalRead(SW1);

  if (blynkConectado && sw1 != ultimoEnviado) {
    Blynk.virtualWrite(VPIN_BLOQUEIO_SW1, sw1 ? 1 : 0);
    ultimoEnviado = sw1;
  }
}

void atualizarContadorTelemetria() {

  if (millis() - ultimoResetContador >= 60000) {
    contadorTelemetriaUltimoMinuto = contadorTelemetriaAtual;
    contadorTelemetriaAtual = 0;
    ultimoResetContador = millis();

    // Envia ao Blynk a quantidade de atualizacoes do ultimo minuto
    if (blynkConectado) {
      Blynk.virtualWrite(VPIN_CONTADOR_TELEMETRIA, (int)contadorTelemetriaUltimoMinuto);
    }

    Serial.print("[Telemetria] Atualizacoes no ultimo minuto: ");
    Serial.println(contadorTelemetriaUltimoMinuto);
  }
}

void enviarStatusWifi() {

  if (!blynkConectado) return;

  static EstadoConexao ultimoEstadoEnviado = WIFI_INICIALIZANDO;
  if (estadoWifi == ultimoEstadoEnviado) return;
  ultimoEstadoEnviado = estadoWifi;

  String status = "";
  switch (estadoWifi) {
    case WIFI_INICIALIZANDO: status = "Inicializando"; break;
    case WIFI_CONECTANDO:    status = "Conectando..."; break;
    case WIFI_CONECTADO:
      status = "Conectado";
      break;
    case WIFI_RECONECTANDO:  status = "Reconectando..."; break;
  }

  Blynk.virtualWrite(VPIN_STATUS_WIFI, status);
  Serial.print("[Status WiFi enviado] ");
  Serial.println(status);
}

// =====================================================

void setup() {

  Serial.begin(115200);

  dht.begin();

  lcd.init();
  lcd.backlight();

  pinMode(LED_VERMELHO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);

  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);

  pinMode(SW1, INPUT);
  pinMode(SW2, INPUT);
  pinMode(SW3, INPUT);
  pinMode(SW4, INPUT);

  pinMode(RGB_R, OUTPUT);
  pinMode(RGB_G, OUTPUT);
  pinMode(RGB_B, OUTPUT);

  estadoBaseBTN1 = digitalRead(BTN1);
  estadoBaseBTN2 = digitalRead(BTN2);
  ultimoEstadoBTN1 = false;
  ultimoEstadoBTN2 = false;

  lcd.setCursor(0,0);
  lcd.print("Inicializando");

  ultimoMinuto = millis();
  ultimoResetContador = millis();

}


void loop() {

  tempAtual = dht.readTemperature();
  umidAtual = dht.readHumidity();

  if (!isnan(tempAtual) && !isnan(umidAtual)) {
    atualizarHistorico();
  }

  // MÁQUINA DE ESTADOS WI-FI/BLYNK
  atualizarConexaoWifi();

  // BTN1

  bool estadoBTN1 = (digitalRead(BTN1) != estadoBaseBTN1);
  bool estadoBTN2 = (digitalRead(BTN2) != estadoBaseBTN2);

  if (estadoBTN1 != ultimoEstadoBTN1) {
    if (estadoBTN1) {
      BTN1Pressionado = true;
      cliqueLongoRegistrado = false;
      inicioPressionamentoBTN1 = millis();
    }
    else {
      if (BTN1Pressionado && !cliqueLongoRegistrado) {
        telaAtual = (TelaLCD)((telaAtual + 1) % 6);
        ultimoLCD = millis();
      }
      BTN1Pressionado = false;
    }
    ultimoEstadoBTN1 = estadoBTN1;
  }

  if (BTN1Pressionado && !cliqueLongoRegistrado && estadoBTN1) {
    if (millis() - inicioPressionamentoBTN1 >= TEMPO_CLIQUE_LONGO) {
      cliqueLongoRegistrado = true;
      modoAutomatico = !modoAutomatico;
      ultimoLCD = millis();
      exibirMensagemModo = true;
      inicioMensagemModo = millis();
    }
  }

  // BTN2 

  if (estadoBTN2 != ultimoEstadoBTN2) {
    if (ultimoEstadoBTN2 == false && estadoBTN2 == true) {
      tempMin = tempAtual;
      tempMax = tempAtual;
      umidMin = umidAtual;
      umidMax = umidAtual;
    }
    ultimoEstadoBTN2 = estadoBTN2;
  }

  // TROCA AUTOMÁTICA

  if (modoAutomatico && (millis() - ultimoLCD >= INTERVALO_LCD)) {
    ultimoLCD = millis();
    telaAtual = (TelaLCD)((telaAtual + 1) % 6);
  }

  // SWITCHES / LEDS / RGB

  atualizarLedsSimples();
  atualizarRGB();
  enviarBloqueioSW1();

  // LCD

  mostrarTela();

  //  TELEMETRIA

  if (blynkConectado) {

    if (millis() - ultimoEnvioTelemetria >= INTERVALO_TELEMETRIA) {
      ultimoEnvioTelemetria = millis();
      enviarTelemetria();
    }

    if (millis() - ultimoEnvioRSSI >= INTERVALO_ENVIO_RSSI) {
      ultimoEnvioRSSI = millis();
      enviarRSSI();
    }

    atualizarContadorTelemetria();
    enviarStatusWifi();
  }

  // histórico (média por minuto)
  if (millis() - ultimoMinuto >= INTERVALO_MINUTO) {
    ultimoMinuto = millis();
    registrarMediaMinuto();
  }

  // SERIAL (debug)

  Serial.println("==============");
  Serial.print("Temp C: ");
  Serial.println(tempAtual);
  Serial.print("Umid: ");
  Serial.println(umidAtual);
  Serial.print("WiFi: ");
  Serial.print(estadoWifi);
  Serial.print(" | Blynk: ");
  Serial.println(blynkConectado ? "ON" : "OFF");

  delay(100);
}