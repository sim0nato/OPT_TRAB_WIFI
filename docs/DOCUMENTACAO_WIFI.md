# Documentação do Projeto — Monitoramento de Temperatura usando Wi-Fi e ESP32

> Autor: Henrique Eduardo Simonato — 2221101008
> Plataforma escolhida: **Opção A — Blynk**

---

## Sumário

1. [Visão geral da arquitetura](#1-visão-geral-da-arquitetura)
2. [Firmware ESP32 — Diagrama de classes](#2-firmware-esp32--diagrama-de-classes)
3. [Firmware ESP32 — Fluxograma (setup, loop e callbacks)](#3-firmware-esp32--fluxograma-setup-loop-e-callbacks)
4. [Tabela de Datastreams Blynk](#4-tabela-de-datastreams-blynk)
5. [Instruções de configuração e execução](#5-instruções-de-configuração-e-execução)
6. [Dashboard em funcionamento](#6-dashboard-em-funcionamento)
7. [Limitações encontradas](#7-limitações-encontradas)

---

## 1. Visão geral da arquitetura

O ESP32 opera em modo **Station (STA)**, conectando-se à internet via Wi-Fi e comunicando-se com a plataforma **Blynk IoT** para telemetria e controle remoto. O firmware funciona de forma autônoma (display, botões e atuadores operam sem depender da conexão com a nuvem).

```mermaid
flowchart LR
    subgraph ESP32["ESP32 — Firmware"]
        DHT[Sensor DHT22]
        LCD[Display LCD]
        LEDS[LEDs Simples + RGB]
        BTN[Botões / Switches]
        WIFI[Máquina de Estados\nWi-Fi / Blynk]
        DHT --> WIFI
        BTN --> WIFI
        WIFI --> LCD
        WIFI --> LEDS
    end

    subgraph Nuvem["Blynk IoT Cloud"]
        Template[Template / Datastreams]
        Dashboard[Web Dashboard / App]
        Template --> Dashboard
    end

    WIFI <-->|virtualWrite / BLYNK_WRITE\n5s telemetria| Template
```

---

## 2. Firmware ESP32 — Diagrama de classes

O firmware utiliza callbacks da biblioteca **Blynk** (macros `BLYNK_WRITE` e `BLYNK_CONNECTED`) e funções auxiliares organizadas conforme abaixo.

```mermaid
classDiagram
    class FirmwareESP32 {
        -tempAtual, umidAtual : float
        -tempMin, tempMax : float
        -umidMin, umidMax : float
        -historicoTemp[60], historicoUmid[60] : float
        -historicoIndice, historicoContagem : int
        -telaAtual : TelaLCD
        -estadoWifi : EstadoConexao
        -blynkConectado : bool
        -rssiWifi : int
        -led1Ligado, led2Ligado : bool
        -valorR, valorG, valorB : int
        -modoAutomatico : bool
        -contadorTelemetriaAtual : uint32_t
        +setup()
        +loop()
        +atualizarHistorico()
        +registrarMediaMinuto()
        +atualizarRGB()
        +atualizarLedsSimples()
        +mostrarTela()
        +atualizarConexaoWifi()
        +enviarTelemetria()
        +enviarRSSI()
        +enviarBloqueioSW1()
        +enviarStatusWifi()
        +atualizarContadorTelemetria()
    }

    class EstadoConexao {
        <<enumeration>>
        WIFI_INICIALIZANDO
        WIFI_CONECTANDO
        WIFI_CONECTADO
        WIFI_RECONECTANDO
    }

    class TelaLCD {
        <<enumeration>>
        TELA_CELSIUS
        TELA_FAHRENHEIT
        TELA_TEMP_HIST_C
        TELA_TEMP_HIST_F
        TELA_UMID_HIST
        TELA_STATUS
    }

    class BlynkCallbacks {
        <<Blynk macros>>
        +BLYNK_WRITE(VPIN_LED1)
        +BLYNK_WRITE(VPIN_LED2)
        +BLYNK_WRITE(VPIN_RGB_R)
        +BLYNK_WRITE(VPIN_RGB_G)
        +BLYNK_WRITE(VPIN_RGB_B)
        +BLYNK_WRITE(VPIN_RESET_MINMAX)
        +BLYNK_CONNECTED()
    }

    FirmwareESP32 --> EstadoConexao : usa
    FirmwareESP32 --> TelaLCD : usa
    FirmwareESP32 --> BlynkCallbacks : registra
```

### Descrição das funções principais

| Função | Descrição |
|---|---|
| `atualizarConexaoWifi()` | Máquina de estados de conexão Wi-Fi: `INICIALIZANDO → CONECTANDO → CONECTADO → RECONECTANDO`. O restante do firmware continua funcionando em qualquer estado. |
| `enviarTelemetria()` | Envia temperatura (°C, °F e escala escolhida pelo SW4), umidade e incrementa o contador de atualizações. Chamada a cada **5 s** quando conectado. |
| `enviarRSSI()` | Lê `WiFi.RSSI()` e publica no datastream `V3`. Chamada a cada **7 s** quando conectado. |
| `enviarBloqueioSW1()` | Publica o estado do SW1 (modo local/remoto) no datastream `V8` somente quando o valor muda. |
| `enviarStatusWifi()` | Publica texto descritivo do estado da conexão em `V6` somente quando o estado muda. |
| `atualizarContadorTelemetria()` | A cada 60 s, publica no `V13` a quantidade de envios de telemetria do último minuto e zera o acumulador. |
| `atualizarLedsSimples()` | Se SW1 = HIGH (modo local), LED1/LED2 seguem SW2/SW3. Se SW1 = LOW (modo remoto), seguem os valores definidos pelos callbacks Blynk. Publica mudanças no dashboard. |
| `atualizarRGB()` | Aplica PWM invertido nos pinos RGB (ânodo comum): `analogWrite(pino, 255 - valor)`. |
| `atualizarHistorico()` | Atualiza mín/máx e acumula soma para a média do minuto. |
| `registrarMediaMinuto()` | A cada 60 s, calcula a média do minuto e armazena no vetor circular de 60 posições. |
| `mostrarTela()` | Renderiza no LCD a tela correspondente a `telaAtual` (6 telas possíveis). |

### Descrição dos callbacks Blynk

| Callback | Virtual Pin | Descrição |
|---|---|---|
| `BLYNK_WRITE(VPIN_LED1)` | V4 | Recebe comando do dashboard para LED1. Ignorado se SW1 = modo local. |
| `BLYNK_WRITE(VPIN_LED2)` | V5 | Recebe comando do dashboard para LED2. Ignorado se SW1 = modo local. |
| `BLYNK_WRITE(VPIN_RGB_R)` | V10 | Atualiza componente Vermelho do RGB. Ignorado se SW1 = modo local. |
| `BLYNK_WRITE(VPIN_RGB_G)` | V11 | Atualiza componente Verde do RGB. Ignorado se SW1 = modo local. |
| `BLYNK_WRITE(VPIN_RGB_B)` | V12 | Atualiza componente Azul do RGB. Ignorado se SW1 = modo local. |
| `BLYNK_WRITE(VPIN_RESET_MINMAX)` | V7 | Recebe valor `1` (botão Push) e reseta mín/máx para os valores atuais. |
| `BLYNK_CONNECTED()` | — | Chamado ao (re)conectar ao servidor Blynk. Executa `syncVirtual(V4, V5)` para sincronizar estado dos LEDs. |

---

## 3. Firmware ESP32 — Fluxograma (setup, loop e callbacks)

### 3.1. `setup()`

```mermaid
flowchart TD
    A[Início] --> B[Serial.begin 115200]
    B --> C[dht.begin / lcd.init / lcd.backlight]
    C --> D["pinMode: LEDs, Botões, Switches, RGB"]
    D --> E[Captura estado base BTN1 / BTN2]
    E --> F["lcd.print('Inicializando')"]
    F --> G[Inicializa contadores e timers]
    G --> H["Wi-Fi/Blynk NÃO é iniciado aqui —\ninicia no primeiro loop via máquina de estados"]
    H --> I[Início do loop]
```

> O firmware não bloqueia no `setup()` aguardando a rede. A conexão Wi-Fi é iniciada de forma não-bloqueante no `loop()`, permitindo que sensores, display e botões funcionem imediatamente.

### 3.2. `loop()`

```mermaid
flowchart TD
    A[Início do loop] --> B["Lê DHT22: tempAtual, umidAtual"]
    B --> C{Leitura válida?}
    C -->|Sim| D[atualizarHistorico: min/max + acumula média]
    C -->|Não| E[Ignora leitura]
    D --> F
    E --> F[atualizarConexaoWifi]
    F --> G["Verifica BTN1:\nclique simples = troca tela\nclique longo 3s = alterna auto/manual"]
    G --> H["Verifica BTN2:\nreseta mín/máx"]
    H --> I{Modo automático e passou 2.5s?}
    I -->|Sim| J[Avança tela automaticamente]
    I -->|Não| K[Mantém tela atual]
    J --> L
    K --> L["atualizarLedsSimples()\natualizarRGB()\nenviarBloqueioSW1()"]
    L --> M[mostrarTela no LCD]
    M --> N{blynkConectado?}
    N -->|Sim| O{Passou 5s desde último envio?}
    O -->|Sim| P[enviarTelemetria]
    O -->|Não| Q
    P --> Q{Passou 7s desde último RSSI?}
    Q -->|Sim| R[enviarRSSI]
    Q -->|Não| S
    R --> S[atualizarContadorTelemetria]
    S --> T[enviarStatusWifi]
    N -->|Não| U
    T --> U{Passou 60s desde última média?}
    U -->|Sim| V[registrarMediaMinuto]
    U -->|Não| W
    V --> W[Log de debug via Serial]
    W --> X["delay(100ms)"]
    X --> A
```

### 3.3. Máquina de estados Wi-Fi (`atualizarConexaoWifi`)

```mermaid
stateDiagram-v2
    [*] --> INICIALIZANDO
    INICIALIZANDO --> CONECTANDO : WiFi.begin
    CONECTANDO --> CONECTADO : WL_CONNECTED\nBlynk.config(token)
    CONECTANDO --> RECONECTANDO : timeout 15s
    CONECTADO --> RECONECTANDO : WiFi perdido\nblynkConectado=false
    CONECTADO --> CONECTADO : Blynk.run\na cada loop
    RECONECTANDO --> CONECTANDO : intervalo 5s\nWiFi.begin novamente
```

### 3.4. Callbacks Blynk (eventos assíncronos)

```mermaid
flowchart TD
    subgraph BLYNK_CONNECTED
        A1[Blynk conectado] --> A2[blynkConectado = true]
        A2 --> A3["syncVirtual(V4, V5)\nsincroniza LEDs"]
    end
    subgraph BLYNK_WRITE_LED1_LED2
        B1[Dashboard escreve V4 ou V5] --> B2{SW1 = modo local?}
        B2 -->|Sim| B3[Ignora comando]
        B2 -->|Não| B4[Atualiza led1Ligado / led2Ligado]
    end
    subgraph BLYNK_WRITE_RGB
        C1["Dashboard escreve V10, V11 ou V12"] --> C2{SW1 = modo local?}
        C2 -->|Sim| C3[Ignora comando]
        C2 -->|Não| C4[Atualiza valorR / valorG / valorB]
    end
    subgraph BLYNK_WRITE_RESET
        D1[Dashboard escreve V7 com valor 1] --> D2["Reset: min/max = valores atuais"]
    end
```

---

## 4. Tabela de Datastreams Blynk

Detalhamento completo dos virtual pins configurados no template Blynk, com tipo de dado e direção do fluxo.

| Virtual Pin | Nome no Dashboard | Tipo de dado | Direção | Descrição |
|---|---|---|---|---|
| V0 | Temperatura °C | Double | ESP32 → Blynk | Temperatura atual em Celsius. Publicada a cada 5 s via `virtualWrite`. |
| V1 | Temperatura °F | Double | ESP32 → Blynk | Temperatura atual em Fahrenheit. Publicada a cada 5 s. |
| V2 | Umidade | Double | ESP32 → Blynk | Umidade relativa (%). Publicada a cada 5 s. |
| V3 | RSSI | Integer | ESP32 → Blynk | Intensidade do sinal Wi-Fi em dBm (`WiFi.RSSI()`). Publicado a cada 7 s. |
| V4 | LED 1 | Integer (0/1) | **Bidirecional** | Estado do LED vermelho. ESP32 publica mudanças locais (SW2); dashboard envia comandos de ligar/desligar. |
| V5 | LED 2 | Integer (0/1) | **Bidirecional** | Estado do LED verde. ESP32 publica mudanças locais (SW3); dashboard envia comandos de ligar/desligar. |
| V7 | Reset Mín/Máx | Integer (0/1) | Blynk → ESP32 | Botão Push no dashboard. Ao receber valor `1`, reseta mín/máx para os valores atuais. |
| V8 | Bloqueio SW1 | Integer (0/1) | ESP32 → Blynk | Estado do Switch 1 (0 = modo remoto, 1 = modo local). Publicado somente quando muda. |
| V9 | Temp. gráfico | Double | ESP32 → Blynk | Temperatura na escala definida pelo SW4: °C (SW4=LOW) ou °F (SW4=HIGH). Usada como série única no Superchart. |
| V10 | RGB — Vermelho | Integer (0–255) | Blynk → ESP32 | Componente R do LED RGB. Controlado por slider no dashboard. |
| V11 | RGB — Verde | Integer (0–255) | Blynk → ESP32 | Componente G do LED RGB. Controlado por slider no dashboard. |
| V12 | RGB — Azul | Integer (0–255) | Blynk → ESP32 | Componente B do LED RGB. Controlado por slider no dashboard. |
| V13 | Contador Telemetria | Integer | ESP32 → Blynk | Quantidade de envios de telemetria no último minuto. Publicado a cada 60 s. |
| V6 | Status Wi-Fi | String | ESP32 → Blynk | Texto descritivo do estado da conexão (ex: `"Conectado | IP: 192.168.x.x"`). Publicado somente quando muda. |

---

## 5. Instruções de configuração e execução

### 5.1. Configurar o template no Blynk

1. Crie uma conta em [blynk.io](https://blynk.io) e acesse o console web.
2. Vá em **Templates → New Template**, defina um nome (ex: `Monitor ESP32`) e o hardware como **ESP32**.
3. Na aba **Datastreams**, crie um datastream para cada virtual pin descrito na tabela da seção 4, respeitando os tipos de dado indicados.
4. Na aba **Web Dashboard**, monte o painel com os seguintes widgets:
   - **Label / Gauge** para V0 (°C), V1 (°F) e V2 (umidade).
   - **Superchart** para V9 (temperatura escala SW4) e V2 (umidade) — eixo X: tempo, últimos 60 min.
   - **Superchart** para V3 (RSSI) — últimos 60 s.
   - **Switch** para V4 e V5 (LEDs).
   - **Slider** (×3) para V10, V11 e V12 (RGB), intervalo 0–255.
   - **Button** (modo Push) para V7 (reset mín/máx).
   - **Label** para V13 (contador) e V14 (status Wi-Fi).
5. Acesse **Devices → Add New Device**, selecione o template criado e copie o **Auth Token** gerado.

### 5.2. Configurar as credenciais (arquivo `secrets.h`)

Crie o arquivo `secrets.h` na mesma pasta do `firmware_wifi_blynk.ino` com o seguinte conteúdo — **este arquivo não deve ser versionado no GitHub** (adicione-o ao `.gitignore`):

```cpp
#define BLYNK_TEMPLATE_ID   "SEU_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "SEU_NOME_DO_TEMPLATE"
#define BLYNK_AUTH_TOKEN    "SEU_AUTH_TOKEN"
#define WIFI_SSID           "NOME_DA_SUA_REDE"
#define WIFI_PASSWORD       "SENHA_DA_SUA_REDE"
```

### 5.3. Instalar bibliotecas (Arduino IDE)

Instale as seguintes bibliotecas via **Library Manager**:

| Biblioteca | Autor |
|---|---|
| `Blynk` | Volodymyr Shymanskyy |
| `LiquidCrystal_I2C` | Frank de Brabander |
| `DHT sensor library` | Adafruit |
| `Adafruit Unified Sensor` | Adafruit |

### 5.4. Compilar e gravar o firmware

1. Abra `firmware_wifi_blynk.ino` na Arduino IDE.
2. Em **Ferramentas → Placa**, selecione *ESP32 Dev Module*.
3. Selecione a porta serial do ESP32 conectado via USB.
4. Clique em **Verificar** e depois em **Carregar**.
5. Abra o **Monitor Serial** em **115200 baud** para acompanhar o log de conexão Wi-Fi e Blynk.

### 5.5. Testar o dashboard

1. Acesse o **Web Dashboard** no console Blynk ou abra o **app Blynk** no smartphone e faça login.
2. O dispositivo deve aparecer como **Online** após o ESP32 conectar-se ao Wi-Fi e ao servidor Blynk.
3. Verifique se os valores de temperatura e umidade atualizam a cada 5 s.
4. Teste os controles de LED e RGB — com o SW1 físico em modo remoto (LOW), os comandos do dashboard devem ser aplicados imediatamente.

---

## 6. Dashboard em funcionamento

![Dashboard Blynk](DASHBOARD.png)

O dashboard exibe em tempo real:

- **Painel de monitoramento** (topo esquerdo e centro): valores numéricos de temperatura em °C e °F e umidade, além dos gráficos históricos de Temperatura SW4 (escala definida pelo SW4 físico) e Umidade ao longo do tempo.
- **Painel de controle** (inferior esquerdo): toggles para LED Vermelho e LED Verde, sliders individuais R, G, B para o LED RGB e botão de reset de mín/máx.
- **Painel de conexão** (inferior direito): RSSI atual (-52 dBm), status da conexão ("Conectado") e contador de atualizações de telemetria no último minuto (ATT: 12, equivalente a 60s ÷ 5s de intervalo).

## 7. Limitações encontradas

- **Plano gratuito do Blynk**: o plano gratuito limita o número de datastreams e a frequência de atualização do Superchart. O intervalo de telemetria foi definido em 5 s, dentro do limite permitido, mas a retenção de histórico no gráfico pode ser inferior a 60 minutos dependendo da configuração do plano.
- **RGB via sliders separados**: a ausência de um widget *Color Picker* nativo com suporte a `zRGB` no plano gratuito levou ao uso de três sliders independentes (V10, V11, V12) para controle do LED RGB. A experiência de uso é equivalente, porém menos fluida que um color picker único.
- **Histórico de 60 minutos**: o vetor circular de médias por minuto é mantido apenas na memória RAM do ESP32. Reinicializações do dispositivo apagam o histórico local; o Blynk armazena o histórico no servidor, mas sujeito aos limites do plano.
