# Peu Status

Painel de disponibilidade para salas e estações de trabalho, construído com
ESP32-S3, display ILI9341 de 2,8 polegadas e touch resistivo XPT2046.

O estado pode ser alterado pela tela ou por uma interface web responsiva. Todos
os clientes conectados recebem as mudanças em tempo real.

O mesmo código gera duas edições:

- `standalone`: administração e OTA completamente locais.
- `managed`: vínculo HTTPS com um portal, telemetria, comandos e OTA remotos.

## Funcionalidades

- Quatro estados visuais:
  - Livre
  - Em reunião
  - Ausente
  - Não perturbe
- LED RGB integrado sincronizado com o estado.
- Interface web responsiva.
- Sincronização em tempo real por Server-Sent Events (SSE).
- Controle pelo touch resistivo.
- Calibração do touch persistida na NVS.
- Configuração inicial do Wi-Fi por portal cativo.
- Nome e hostname configuráveis.
- Endereço local via mDNS.
- Status e credenciais Wi-Fi persistidos.
- Página administrativa separada.
- Diagnóstico de memória, rede e reinicialização.
- Atualização de firmware pelo navegador ou ArduinoOTA.
- Endpoint JSON público para monitoramento.
- Autenticação Digest e proteção CSRF nas ações administrativas.
- Senha administrativa configurável e persistente.
- Recuperação automática após perda prolongada do Wi-Fi.
- Restauração por botão BOOT.
- Pacote de release com imagem OTA, imagem completa e SHA-256.

## Hardware

### Microcontrolador

- ESP32-S3 N16R8
- 16 MB de flash
- 8 MB de PSRAM OPI
- USB Serial/JTAG

### Display

- Modelo: GMT028-06 ou equivalente
- Controlador: ILI9341
- Resolução: 240 × 320
- Interface: SPI
- Orientação utilizada: paisagem, 320 × 240

### Touch

- Controlador: XPT2046
- Tipo: resistivo
- Interface: SPI independente
- O sinal `T_IRQ` não está conectado; o firmware consulta o controlador
  periodicamente.

### LED de status

O LED RGB endereçável integrado usa o GPIO48 e acompanha o estado:

| Estado | Cor |
|---|---|
| Livre | Verde |
| Em reunião | Vermelho |
| Ausente | Amarelo |
| Não perturbe | Azul |

O brilho é reduzido para evitar excesso de luminosidade e consumo. O GPIO pode
ser alterado pela flag `PEU_RGB_LED_PIN` no `platformio.ini`.

## Pinagem

### Display ILI9341

| Sinal | GPIO ESP32-S3 |
|---|---:|
| MOSI / SDI | 45 |
| SCLK | 3 |
| MISO / SDO | 46 |
| CS | 14 |
| DC | 47 |
| RESET | 21 |
| LED / backlight | 0 |

O backlight está ligado ao GPIO0 na placa, mas o firmware atual não controla o
brilho. GPIO0 também participa do modo de boot, portanto qualquer controle
futuro deve ocorrer somente depois da inicialização.

### Touch XPT2046

| Sinal | GPIO ESP32-S3 |
|---|---:|
| T_CLK | 42 |
| T_DIN / MOSI | 2 |
| T_DO / MISO | 41 |
| T_CS | 1 |
| T_IRQ | Não conectado |

O display e o touch utilizam barramentos SPI separados. Isso é importante: a
configuração touch interna da `TFT_eSPI`, que pressupõe barramento
compartilhado, não deve ser habilitada.

## Dependências

As dependências são instaladas automaticamente pelo PlatformIO:

- AsyncTCP
- ArduinoJson
- TFT_eSPI
- ESPAsyncWebServer
- WiFiManager
- XPT2046_Touchscreen

A versão da biblioteca XPT2046 está fixada em um commit oficial para tornar a
compilação reproduzível.

## Compilação

Requisitos:

- Visual Studio Code
- Extensão PlatformIO IDE
- Cabo USB de dados

Firmware standalone:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e standalone
```

Firmware gerenciado:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e managed
```

Para limpar os artefatos:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e standalone -t clean
```

## Upload USB

A porta configurada em `platformio.ini` é `COM9`.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e standalone -t upload
```

Se a porta estiver ocupada, feche o Monitor Serial antes do upload.

## Monitor Serial

Velocidade: `115200`.

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" device monitor -p COM9 -b 115200
```

Os logs mostram:

- Motivo do reset
- Memória flash e PSRAM
- Nome e hostname
- Status restaurado
- Inicialização do touch
- Pontos de calibração
- Conexão Wi-Fi
- Endereços HTTP e mDNS
- Atualizações OTA

## Primeiro boot

### 1. Calibração do touch

Se não existir calibração salva, serão mostradas quatro cruzes.

1. Toque no centro da cruz.
2. Solte completamente.
3. Repita nas quatro posições.

Os valores são salvos no namespace `peu-touch` da NVS. Se nenhum toque válido
for detectado durante o limite configurado, o dispositivo continua sem touch e
tenta calibrar novamente no próximo boot.

### 2. Configuração do Wi-Fi

Quando não encontra credenciais válidas, o dispositivo cria um ponto de
acesso:

```text
peu-status-setup
```

Senha:

```text
peustatus
```

Conecte o celular nessa rede e abra:

```text
http://192.168.4.1
```

Escolha a rede Wi-Fi, informe a senha e salve. As credenciais são mantidas pela
NVS do ESP32.

## Acesso à interface

Depois da conexão, use o IP mostrado na tela ou:

```text
http://peu-status.local
```

Credenciais padrão:

```text
Usuário: admin
Senha: peustatus
```

O navegador pode armazenar credenciais Digest. Se uma senha anterior continuar
sendo utilizada, abra uma janela anônima ou feche totalmente o navegador.

## Páginas web

### Painel principal

```text
/
```

Contém somente o controle dos quatro estados. A engrenagem abre a administração.

### Configurações

```text
/settings
```

Permite:

- Alterar o nome do dispositivo
- Alterar a senha administrativa
- Ver diagnóstico
- Abrir o portal para trocar o Wi-Fi
- Apagar somente as credenciais Wi-Fi
- Reiniciar
- Enviar firmware `.bin`

Após mudar o nome, reinicie o dispositivo. O novo nome passa a definir:

- Cabeçalho da tela
- Título da interface
- Hostname Wi-Fi
- Endereço mDNS
- Nome OTA
- Nome do ponto de acesso de configuração

O hostname é gerado em minúsculas, sem espaços, com até 31 caracteres.

## Controle pelo touch

Na tela normal:

1. Um toque curto abre o menu.
2. Um toque longo também abre o menu.
3. Toque em um dos quatro cartões para alterar o estado.
4. Toque fora dos cartões para voltar.

A alteração:

- Atualiza o display
- É salva na NVS
- É enviada por SSE aos navegadores
- Aparece imediatamente no endpoint `/status`

## API

### Estado atual

```http
GET /api/status
```

Requer autenticação.

Resposta:

```json
{
  "status": "livre",
  "label": "Disponivel"
}
```

### Alterar estado

```http
POST /api/status
Content-Type: application/json
X-CSRF-Token: TOKEN
```

```json
{
  "status": "reuniao"
}
```

Valores permitidos:

- `livre`
- `reuniao`
- `ausente`
- `nao_perturbe`

O corpo JSON é limitado a 256 bytes e montado corretamente mesmo quando chega
fragmentado.

### Monitoramento público

```http
GET /status
```

Essa rota é somente leitura, não exige autenticação e envia
`Access-Control-Allow-Origin: *`, permitindo consumo por uma central futura.

Exemplo:

```json
{
  "schema_version": 1,
  "status": "livre",
  "status_label": "Disponivel",
  "device_name": "Peu Status",
  "hostname": "peu-status",
  "device_id": "A4:CB:8F:F9:57:74",
  "version": "2.0.0",
  "uptime_ms": 120000,
  "free_heap": 240000,
  "min_free_heap": 220000,
  "psram_free": 8300000,
  "rssi": -52,
  "ip": "192.168.1.50",
  "ssid": "Minha rede",
  "wifi_connected": true,
  "reset_reason": "Energia ligada"
}
```

Campos podem ser acrescentados em versões futuras. Uma central deve verificar
`schema_version` antes de interpretar a resposta.

### Eventos em tempo real

```text
GET /events
```

Canal SSE autenticado. Eventos emitidos:

- `status`
- `diagnostics`

O diagnóstico é atualizado a cada cinco segundos.

## Segurança

O projeto utiliza:

- Autenticação HTTP Digest
- Token CSRF aleatório gerado em cada boot
- Proteção das ações que alteram estado
- Confirmação visual para ações destrutivas
- Senha no portal WPA2
- Senha na atualização ArduinoOTA
- Limite de tamanho para JSON
- Cabeçalhos de segurança HTTP
- Validação de extensão, tamanho, formato e chip do firmware OTA
- Bloqueio de uploads OTA simultâneos

O endpoint público `/status` não permite mudanças.

Este é um dispositivo para rede local. HTTP Digest evita enviar diretamente a
senha, mas não fornece criptografia equivalente a HTTPS. Não exponha a porta 80
do ESP32 diretamente à internet.

## Atualização OTA

### Pelo navegador

1. Compile o projeto.
2. Abra `/settings`.
3. Selecione:

```text
.pio/build/standalone/firmware.bin
```

4. Confirme a instalação.

A tela mostra o progresso e o dispositivo reinicia ao concluir.

O upload aceita somente imagens `.bin` para ESP32-S3 que caibam na partição
OTA. O progresso da tela é atualizado apenas quando a porcentagem muda, evitando
tráfego SPI desnecessário.

### Pelo PlatformIO

O ArduinoOTA também é iniciado com o hostname configurado e a senha
administrativa atual. Para utilizar upload OTA pelo PlatformIO, crie um ambiente
específico com `upload_protocol = espota` e o endereço IP atual.

## Persistência

Dados armazenados na NVS:

| Namespace | Conteúdo |
|---|---|
| `peu-status` | Estado atual |
| `peu-config` | Nome do dispositivo |
| `peu-security` | Senha administrativa |
| `peu-touch` | Calibração do touch |
| `peu-managed` | URL, CA, código e token do portal |
| WiFiManager/Arduino | Credenciais Wi-Fi |

O estado só é gravado quando realmente muda, reduzindo desgaste da flash.

## Recuperação

Se o Wi-Fi cair, o firmware tenta reconectar a cada 15 segundos. Após dois
minutos desconectado, abre automaticamente o portal de configuração.

Durante o funcionamento normal, mantenha o botão `BOOT` pressionado e solte:

- Entre 3 e 7 segundos: apaga somente as credenciais Wi-Fi e reinicia.
- Após 8 segundos: restaura Wi-Fi, nome, senha, status e calibração do touch.

A tela mostra a ação selecionada antes da confirmação. Pressionar BOOT durante
a energização pode colocar o ESP32-S3 no modo de gravação; use essa recuperação
com o firmware já iniciado.

## Pacote de release

Todo build bem-sucedido gera `release/<versão>/<variante>/` contendo:

- `peu-status-<variante>-ota.bin`: atualização OTA.
- `peu-status-<variante>-factory.bin`: imagem completa no offset `0x0`.
- `bootloader.bin`, `partitions.bin` e `boot_app0.bin`.
- `SHA256SUMS.txt`.
- `peu-status-<variante>-<versão>.zip`.

Para gravar a imagem completa:

```powershell
python "$env:USERPROFILE\.platformio\packages\tool-esptoolpy\esptool.py" `
  --chip esp32s3 --port COM9 write_flash 0x0 `
  release\3.1.0\standalone\peu-status-standalone-factory.bin
```

## Modo gerenciado

No firmware `managed`, acesse `/settings` para informar:

- URL HTTPS do portal.
- Certificado CA raiz em formato PEM.
- Código de pareamento exibido pelo dispositivo.

Depois do vínculo, o ESP32 envia heartbeat, consulta comandos e confirma cada
execução. Touch, Wi-Fi, senha administrativa e status local continuam
funcionando quando o portal está indisponível. Nome e OTA local ficam
bloqueados para evitar divergência com a administração central.

O contrato completo que o portal deve implementar está em
[`docs/MANAGED_API.md`](docs/MANAGED_API.md).

## Estrutura do projeto

```text
include/
  User_Setup.h       Configuração local da TFT_eSPI

src/
  main.cpp           Inicialização e orquestração
  display.*          Desenho do LCD
  touch.*            XPT2046, calibração e interação
  status.*           Estado e persistência
  status_led.*       LED RGB integrado
  network.*          Wi-Fi, portal, mDNS e ArduinoOTA
  managed_client.*   Pareamento, heartbeat e comandos do portal
  product_mode.h     Seleção standalone/managed
  web_server.*       HTTP, API, SSE e OTA web
  web.h              Páginas HTML embarcadas
  security.*         Digest e CSRF
  diagnostics.*      Métricas e motivo do reset
  device_config.*    Nome e hostname persistentes
```

## Solução de problemas

### `COM9` ocupada

Feche o Monitor Serial e tente o upload novamente.

### A página recusa a conexão

- Aguarde o boot terminar.
- Confirme que celular e ESP32 estão na mesma rede.
- Use `http://`, não `https://`.
- Tente o IP mostrado na tela.
- Alguns roteadores não suportam `.local`; nesse caso use o IP.

### Credenciais web não funcionam

- Usuário: `admin`
- Senha: `peustatus`
- Teste em janela anônima para descartar credenciais em cache.

### Portal Wi-Fi não abre automaticamente

Acesse manualmente:

```text
http://192.168.4.1
```

Desative temporariamente os dados móveis do celular.

### Tela funciona, mas o touch não responde

Confirme:

```text
T_CLK  → GPIO42
T_DIN  → GPIO2
T_DO   → GPIO41
T_CS   → GPIO1
```

O `T_IRQ` não é necessário nesta placa.

### Recalibrar o touch

A calibração fica no namespace `peu-touch`. Atualmente, a forma mais simples de
forçar nova calibração é apagar a flash inteira:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e standalone -t erase
```

Isso também remove Wi-Fi, nome e status. Uma ação administrativa para apagar
somente a calibração pode ser adicionada futuramente.

### Apagar completamente a configuração

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e standalone -t erase
```

Depois faça upload novamente.

## Licenças

Este projeto utiliza bibliotecas de terceiros com suas respectivas licenças.
Consulte os repositórios de cada dependência antes de redistribuir firmware ou
código-fonte.
