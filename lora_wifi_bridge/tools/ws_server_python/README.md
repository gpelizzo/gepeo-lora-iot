# LoRa WiFi Bridge - Test Server

Serveur de test Python pour le firmware LoRa WiFi Bridge.

## Installation

```bash
cd tools/ws_server_python
pip install -r requirements.txt
```

## Usage

### HTTP (dev local)
```bash
python main.py --port 8080
```

### HTTPS (self-signed)
```bash
python main.py --ssl --ssl-port 8443
```

## Endpoints

| Endpoint | Methode | Description |
|----------|---------|-------------|
| `/api/auth/login` | POST | Authentification (retourne JWT) |
| `/api/sensor/` | POST | Reception donnees capteur |
| `/ws` | WebSocket | Communication temps reel |
| `/health` | GET | Health check |

## Credentials de test

- Username: `admin`
- Password: `admin123`

## Test avec curl

```bash
# Auth
curl -X POST http://localhost:8080/api/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"admin","password":"admin123"}'

# Sensor data (avec token)
curl -X POST http://localhost:8080/api/sensor/ \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer <TOKEN>" \
  -d '{"gateway":"GW01","slave_addr":1,"rssi":-50,"snr":10,"temperature":22.5,"humidity":55.0}'
```

## Test WebSocket

```bash
# Avec websocat
websocat ws://localhost:8080/ws
```

## Configuration firmware

Pour tester en HTTP local, modifier les settings du firmware:
- API Host: `192.168.x.x` (IP du PC)
- API Port: `8080`
- API Username: `admin`
- API Password: `admin123`
