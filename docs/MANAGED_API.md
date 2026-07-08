# Contrato da API gerenciada

Este documento define o contrato HTTP entre o firmware `managed` e o portal.
Todos os endpoints usam JSON UTF-8 sob `/api/v1`.

## Segurança

- O endereço do portal deve começar com `https://`.
- O ESP32 valida o servidor usando o certificado CA PEM configurado localmente.
- Depois do vínculo, cada requisição usa
  `Authorization: Bearer <device_token>`.
- O token deve ser aleatório, exclusivo por dispositivo, revogável e possuir
  pelo menos 24 caracteres.
- O token nunca é devolvido pela API local do ESP32.
- Imagens OTA precisam ser servidas pelo mesmo endereço-base do portal.

Para produção, recomenda-se também habilitar Secure Boot e Flash Encryption no
ESP32-S3. Sem isso, alguém com acesso físico pode extrair dados da flash.

## Identificador

`device_id` é o MAC Wi-Fi em minúsculas e sem separadores:

```text
a4cb8ff95774
```

## Pareamento

O firmware gera um código de oito caracteres e o exibe em `/settings`.
O usuário cadastra esse código no portal.

```http
POST /api/v1/devices/enroll
Content-Type: application/json
```

```json
{
  "device_id": "a4cb8ff95774",
  "pairing_code": "7KMP2XQH",
  "firmware_version": "3.1.0",
  "product_mode": "managed"
}
```

Enquanto o código não for reconhecido, o portal responde `202` ou `404`.
Depois da aprovação:

```json
{
  "device_token": "token-aleatorio-individual-com-alta-entropia"
}
```

## Heartbeat

Enviado a cada 30 segundos:

```http
POST /api/v1/devices/{device_id}/heartbeat
Authorization: Bearer TOKEN
```

```json
{
  "schema_version": 1,
  "status": "livre",
  "diagnostics": {
    "device_name": "Recepção",
    "hostname": "recepcao",
    "device_id": "A4:CB:8F:F9:57:74",
    "version": "3.1.0",
    "product_mode": "managed",
    "uptime_ms": 120000,
    "free_heap": 240000,
    "min_free_heap": 220000,
    "psram_free": 8300000,
    "rssi": -52,
    "ip": "192.168.1.50",
    "ssid": "Empresa",
    "wifi_connected": true,
    "reset_reason": "Energia ligada"
  }
}
```

O portal responde `200` ou `204`. Respostas `401` e `403` apagam o token local
e fazem o dispositivo voltar ao pareamento.

## Consulta de comandos

```http
GET /api/v1/devices/{device_id}/commands?limit=5
Authorization: Bearer TOKEN
```

```json
{
  "commands": [
    {
      "id": "cmd_01",
      "type": "set_status",
      "payload": {
        "status": "reuniao"
      }
    }
  ]
}
```

Tipos suportados:

| Tipo | Payload | Efeito |
|---|---|---|
| `set_status` | `{"status":"livre"}` | Altera tela, LED e persistência |
| `set_name` | `{"name":"Sala 01"}` | Altera identidade e reinicia |
| `restart` | `{}` | Reinicia o dispositivo |
| `update_firmware` | `{"url":"https://portal/...bin"}` | Executa OTA HTTPS |

O endpoint de firmware deve informar `Content-Length` e, preferencialmente,
`x-MD5`, utilizado pela biblioteca de atualização do ESP32.
O portal deve entregar exclusivamente o artefato `managed`; instalar o binário
`standalone` remove o vínculo com o portal na próxima inicialização.

## Confirmação de comandos

```http
POST /api/v1/devices/{device_id}/commands/{command_id}/ack
Authorization: Bearer TOKEN
```

```json
{
  "result": "completed",
  "message": "status alterado"
}
```

Resultados possíveis: `accepted`, `completed` e `rejected`.

O portal deve entregar comandos de forma idempotente e mantê-los na fila até
receber a confirmação. O mesmo `id` não deve representar ações diferentes.

## Estratégia offline

- Touch e alteração local de status continuam funcionando sem portal.
- Estado, nome, Wi-Fi e calibração permanecem na NVS.
- O último status é enviado no próximo heartbeat.
- O cliente tenta comandos a cada 5 segundos e heartbeat a cada 30 segundos.
- Falhas HTTPS não reiniciam o dispositivo nem bloqueiam a interface.
- O portal considera o dispositivo offline quando deixa de receber heartbeat
  dentro da janela definida pelo backend, recomendação: 90 segundos.
