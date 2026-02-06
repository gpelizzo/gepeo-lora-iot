# WebSocket Communication Architecture

## Overview

This document describes the communication architecture between the LoRa WiFi Bridge and the backend server using WebSocket for bidirectional real-time communication.

## Architecture Diagram

```
                                    Internet
                                       │
┌─────────────┐    WSS/443    ┌────────┴────────┐     WS/8080     ┌─────────────┐
│   Bridge    │ ════════════► │     Traefik     │ ──────────────► │    Dart     │
│  (RP2350 +  │   TLS 1.3     │  (TLS termination)               │   Backend   │
│   ESP32)    │               │  Let's Encrypt  │                 │   Server    │
└─────────────┘               └─────────────────┘                 └─────────────┘
      │
      │ LoRa 868MHz
      │ RF Protocol v2.2
      ▼
┌─────────────┐
│   Slave     │
│  (WioE5)    │
└─────────────┘
```

## Why WebSocket?

| Approach | Latency | Bidirectional | Server Push | Complexity |
|----------|---------|---------------|-------------|------------|
| HTTP Polling | High (1-30s) | No | No | Low |
| HTTP Long Polling | Medium | No | Partial | Medium |
| **WebSocket** | Low (~10ms) | **Yes** | **Yes** | Medium |
| MQTT | Low (~10ms) | Yes | Yes | High (broker) |

**WebSocket chosen because:**
- Persistent bidirectional connection
- No external broker required (unlike MQTT)
- Native ESP32 AT command support
- Industry standard for IoT (AWS IoT, Azure IoT Hub use similar patterns)

## Authentication Flow

### Step 1: HTTPS Authentication

Bridge authenticates via HTTPS POST to obtain a JWT token.

```
POST /api/v1/auth/device HTTP/1.1
Host: api.example.com
Content-Type: application/json

{
    "device_id": "BR001",
    "device_secret": "a1b2c3d4e5f6..."
}
```

**Response (200 OK):**
```json
{
    "token": "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9...",
    "expires_in": 86400,
    "ws_endpoint": "wss://api.example.com/ws"
}
```

**Response (401 Unauthorized):**
```json
{
    "error": "invalid_credentials",
    "message": "Device ID or secret is invalid"
}
```

### Step 2: WebSocket Connection with Token

After obtaining the JWT token, bridge connects to WebSocket and authenticates:

```
1. Bridge connects: AT+WSOPEN=0,"wss://api.example.com/ws"
2. Bridge sends AUTH message with token
3. Server validates token and responds
4. Bidirectional communication begins
```

### JWT Token Structure

```json
{
    "header": {
        "alg": "HS256",
        "typ": "JWT"
    },
    "payload": {
        "sub": "BR001",
        "iat": 1704067200,
        "exp": 1704153600,
        "scope": "bridge",
        "permissions": ["send_sensor", "receive_cmd"]
    }
}
```

## WebSocket Protocol Messages

### Message Format

All messages are JSON objects with a `type` field.

### Bridge → Server Messages

#### AUTH (Authentication)
```json
{
    "type": "AUTH",
    "token": "eyJhbGciOiJIUzI1NiIs..."
}
```

#### SENSOR (Sensor Data from RF Slave)
```json
{
    "type": "SENSOR",
    "slave_addr": 1,
    "timestamp": 1704067200,
    "data": {
        "temperature": 23.5,
        "humidity": 65.2,
        "battery": 3.3
    }
}
```

#### DOOR (Door State Change)
```json
{
    "type": "DOOR",
    "slave_addr": 2,
    "timestamp": 1704067200,
    "state": "open"
}
```

#### ACK (Command Acknowledgment)
```json
{
    "type": "ACK",
    "cmd_id": "abc123",
    "status": "success",
    "result": {}
}
```

#### HEARTBEAT (Keep-alive)
```json
{
    "type": "HEARTBEAT",
    "uptime": 3600,
    "free_heap": 45000,
    "wifi_rssi": -65
}
```

### Server → Bridge Messages

#### AUTH_OK (Authentication Success)
```json
{
    "type": "AUTH_OK",
    "session_id": "sess_xyz789"
}
```

#### AUTH_FAIL (Authentication Failure)
```json
{
    "type": "AUTH_FAIL",
    "reason": "token_expired"
}
```

#### CMD (Command to Forward via RF)
```json
{
    "type": "CMD",
    "cmd_id": "abc123",
    "slave_addr": 1,
    "action": "SET_LED",
    "params": {
        "state": 1
    },
    "timeout": 5000
}
```

#### PING (Server Keep-alive)
```json
{
    "type": "PING"
}
```

## FreeRTOS Task Architecture

### Single Task Design (Recommended)

```
┌─────────────┐  ┌─────────────┐  ┌─────────────┐
│ vtask_rf    │  │ vtask_sensor│  │ vtask_xxx   │
│ (LoRa RX)   │  │ (HTU21D)    │  │ (other)     │
└──────┬──────┘  └──────┬──────┘  └──────┬──────┘
       │                │                │
       └────────────────┼────────────────┘
                        │
                        ▼
              ┌─────────────────┐
              │   g_wsTxQueue   │  (messages to send)
              └────────┬────────┘
                       │
              ┌────────▼────────┐
              │   vtask_ws      │  ◄── Single task handles all
              │                 │
              │  - Auth flow    │
              │  - Send (TX)    │
              │  - Receive (RX) │
              │  - Reconnect    │
              └────────┬────────┘
                       │
              ┌────────▼────────┐
              │   CAtParser     │
              │  (UART ESP32)   │
              └─────────────────┘
```

### Advantages

- No mutex needed for UART access
- No race conditions
- Centralized reconnection logic
- Clean producer-consumer pattern via queues

### Queue Structures

```cpp
// Message to send via WebSocket
typedef struct {
    WsMsgType_t type;
    uint8_t slaveAddr;
    uint8_t data[WS_MAX_PAYLOAD];
    uint16_t dataLen;
} WsTxMsg_t;

// Command received from server
typedef struct {
    char cmdId[16];
    uint8_t slaveAddr;
    RfCommand_t command;
    uint32_t timeout;
} WsRxCmd_t;

// FreeRTOS queues
QueueHandle_t g_wsTxQueue;  // Other tasks → vtask_ws
QueueHandle_t g_cmdQueue;   // vtask_ws → vtask_rf
```

## Security Layers

| Layer | Mechanism | Purpose |
|-------|-----------|---------|
| Transport | TLS 1.3 (WSS) | Encryption + Integrity |
| Server Auth | Let's Encrypt cert | Verify server identity |
| Device Auth | JWT token | Identify bridge to server |
| Token Obtain | HTTPS + device_secret | Secure token exchange |

### Device Credentials (Stored in EEPROM)

```cpp
struct DeviceCredentials {
    char device_id[16];      // "BR001" - unique device identifier
    char device_secret[64];  // Provisioned secret for auth
    // Token is NOT stored - obtained dynamically
};
```

## Connection State Machine

```
                    ┌──────────────┐
                    │    INIT      │
                    └──────┬───────┘
                           │
                           ▼
                    ┌──────────────┐
        ┌──────────►│  WIFI_WAIT   │◄─────────┐
        │           └──────┬───────┘          │
        │                  │ WiFi connected   │
        │                  ▼                  │
        │           ┌──────────────┐          │
        │           │  AUTH_HTTP   │──────────┤ Auth failed
        │           └──────┬───────┘          │ (retry with backoff)
        │                  │ Got token        │
        │                  ▼                  │
        │           ┌──────────────┐          │
        │           │  WS_CONNECT  │──────────┤ Connect failed
        │           └──────┬───────┘          │
        │                  │ Connected        │
        │                  ▼                  │
        │           ┌──────────────┐          │
        │           │  WS_AUTH     │──────────┤ Auth rejected
        │           └──────┬───────┘          │
        │                  │ AUTH_OK          │
        │                  ▼                  │
        │           ┌──────────────┐          │
WiFi    │           │  CONNECTED   │──────────┘ Disconnected
lost    └───────────│  (normal op) │
                    └──────────────┘
```

## Reconnection Strategy

```cpp
// Exponential backoff with jitter
uint32_t retryDelay = WS_RETRY_INITIAL;  // 5 seconds
const uint32_t WS_RETRY_MAX = 60000;     // 60 seconds max

void onDisconnect() {
    retryDelay = min(retryDelay * 2, WS_RETRY_MAX);
    retryDelay += random(0, 1000);  // Jitter to avoid thundering herd
}

void onConnectSuccess() {
    retryDelay = WS_RETRY_INITIAL;  // Reset on success
}
```

## ESP32 AT Commands Reference

### WebSocket Commands

```
# Open WebSocket connection (WSS = TLS)
AT+WSOPEN=0,"wss://api.example.com/ws"

# Send data (length, then data)
AT+WSSEND=0,42
>{"type":"AUTH","token":"eyJ..."}

# Close connection
AT+WSCLOSE=0

# Check connection state
AT+WSSTATE?
+WSSTATE:0,CONNECTED
```

### URCs (Unsolicited Result Codes)

```
+WSCONNECTED:0           # Connection established
+WSCLOSED:0              # Connection closed
+WSDATA:0,len,data       # Data received from server
```

## Traefik Configuration

### docker-compose.yml

```yaml
version: '3.8'

services:
  traefik:
    image: traefik:v2.10
    command:
      - "--providers.docker=true"
      - "--entrypoints.websecure.address=:443"
      - "--certificatesresolvers.letsencrypt.acme.tlschallenge=true"
      - "--certificatesresolvers.letsencrypt.acme.email=admin@example.com"
      - "--certificatesresolvers.letsencrypt.acme.storage=/letsencrypt/acme.json"
    ports:
      - "443:443"
    volumes:
      - /var/run/docker.sock:/var/run/docker.sock:ro
      - ./letsencrypt:/letsencrypt

  backend:
    image: your-dart-backend
    labels:
      - "traefik.enable=true"
      # HTTPS API routes
      - "traefik.http.routers.api.rule=Host(`api.example.com`) && PathPrefix(`/api`)"
      - "traefik.http.routers.api.entrypoints=websecure"
      - "traefik.http.routers.api.tls.certresolver=letsencrypt"
      # WebSocket routes
      - "traefik.http.routers.ws.rule=Host(`api.example.com`) && PathPrefix(`/ws`)"
      - "traefik.http.routers.ws.entrypoints=websecure"
      - "traefik.http.routers.ws.tls.certresolver=letsencrypt"
      - "traefik.http.services.backend.loadbalancer.server.port=8080"
```

## Device Provisioning

### Provisioning Flow

1. **Manufacturing**: Generate unique `device_id` and `device_secret`
2. **Server Registration**: Create device record in backend database
3. **Device Configuration**: Store credentials via web interface or AT commands

### Settings Storage

```cpp
// CAppSettings additions
struct ApiSettings {
    char serverUrl[64];      // "api.example.com"
    char deviceId[16];       // "BR001"
    char deviceSecret[64];   // Random 256-bit secret (hex encoded)
    uint16_t serverPort;     // 443
};
```

## Testing

### Local WebSocket Server (Python)

```python
# ws_test_server.py
import asyncio
import websockets
import json

async def handler(websocket):
    print(f"[+] Client connected")

    try:
        async for message in websocket:
            data = json.loads(message)
            print(f"[RX] {data}")

            if data.get("type") == "AUTH":
                await websocket.send(json.dumps({
                    "type": "AUTH_OK",
                    "session_id": "test_session"
                }))
            elif data.get("type") == "SENSOR":
                print(f"    Temp: {data['data']['temperature']}C")

    except websockets.ConnectionClosed:
        print(f"[-] Client disconnected")

async def main():
    async with websockets.serve(handler, "0.0.0.0", 8080):
        print("WebSocket server on ws://0.0.0.0:8080")
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())
```

### Run Test Server

```bash
pip install websockets
python ws_test_server.py
```

## References

- [ESP32 AT WebSocket Commands](https://docs.espressif.com/projects/esp-at/en/latest/esp32/AT_Command_Set/websocket_at_commands.html)
- [RFC 6455 - WebSocket Protocol](https://tools.ietf.org/html/rfc6455)
- [JWT RFC 7519](https://tools.ietf.org/html/rfc7519)
- [Traefik Documentation](https://doc.traefik.io/traefik/)
