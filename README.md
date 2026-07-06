# Monitoramento de Temperatura usando Wi-Fi e ESP32

Sistema embarcado baseado em **ESP32** que opera como estação **Wi-Fi (modo STA)**, conectando-se à plataforma **Blynk IoT** para monitoramento remoto de temperatura e umidade (sensor DHT22), controle de LEDs/LED RGB e acompanhamento da qualidade do sinal. O display LCD local e os botões físicos funcionam de forma autônoma, independentemente da conexão com a nuvem.

**Autor:** Henrique Eduardo Simonato — 2221101008
**Plataforma escolhida:** Opção A — Blynk

---

## 🔧 Componentes do projeto

| Componente | Descrição | Local |
|---|---|---|
| Firmware ESP32 | Leitura do DHT22, controle do LCD, LEDs, RGB e comunicação Blynk | [`firmware/firmware_wifi_blynk.ino`](firmware/firmware_wifi_blynk.ino) |
| Credenciais | SSID, senha Wi-Fi e Auth Token Blynk (não versionado) | `firmware/secrets.h` — ver `.gitignore` |
| Documentação completa | Diagramas, tabela de datastreams e instruções | [`docs/DOCUMENTACAO_WIFI.md`](docs/DOCUMENTACAO_WIFI.md) |

## 🖥️ Simulação (Wokwi)

🔗 [Ver projeto no Wokwi](https://wokwi.com/projects/468736218316307457)

## 📡 Datastreams Blynk (resumo)

| Virtual Pin | Dado | Direção |
|---|---|---|
| V0 / V1 / V2 | Temperatura °C, °F e Umidade | ESP32 → Blynk |
| V3 | RSSI Wi-Fi (dBm) | ESP32 → Blynk |
| V4 / V5 | Estado LED 1 e LED 2 | Bidirecional |
| V7 | Reset mín/máx | Blynk → ESP32 |
| V9 | Temperatura (escala SW4) para gráfico | ESP32 → Blynk |
| V10 / V11 / V12 | RGB — R, G, B (0–255) | Blynk → ESP32 |
| V13 | Contador de atualizações por minuto | ESP32 → Blynk |
| V14 | Status da conexão Wi-Fi (texto) | ESP32 → Blynk |

Detalhamento completo em [`docs/DOCUMENTACAO_WIFI.md`](docs/DOCUMENTACAO_WIFI.md#4-tabela-de-datastreams-blynk).

## 🚀 Como compilar e executar

Instruções completas disponíveis em [`docs/DOCUMENTACAO_WIFI.md`](docs/DOCUMENTACAO_WIFI.md#5-instruções-de-configuração-e-execução).

**Resumo rápido:**
1. Crie um template no [Blynk Console](https://blynk.io) com os datastreams da tabela acima e copie o Auth Token.
2. Crie o arquivo `firmware/secrets.h` com suas credenciais Wi-Fi e o Auth Token (não versionado).
3. Instale as bibliotecas `Blynk`, `LiquidCrystal_I2C`, `DHT sensor library` e `Adafruit Unified Sensor` via Arduino IDE Library Manager.
4. Abra `firmware/firmware_wifi_blynk.ino`, selecione a placa *ESP32 Dev Module* e carregue o firmware.
5. Acesse o Web Dashboard ou app Blynk — o dispositivo aparecerá Online após a conexão.

## 📁 Estrutura do repositório

```
.
├── firmware/
│   ├── firmware_wifi_blynk.ino
│   └── secrets.h              ← não versionado (.gitignore)
├── docs/
│   └── DOCUMENTACAO_WIFI.md
└── README.md
```

## 🏷️ Versão

Entrega correspondente à tag [`v1.0`](../../releases/tag/v1.0).
