"""
LoRa WiFi Bridge - Test Server
HTTP + WebSocket server for firmware testing

Usage:
    python main.py                    # HTTP on port 8080
    python main.py --ssl              # HTTPS on port 8443 (self-signed)
    python main.py --port 5000        # Custom port
"""

import argparse
import asyncio
import json
import logging
import os
import ssl
import tempfile
from datetime import datetime, timedelta
from typing import Optional

from fastapi import FastAPI, HTTPException, WebSocket, WebSocketDisconnect, Depends, Response
from fastapi.security import HTTPBearer, HTTPAuthorizationCredentials
from jose import jwt, JWTError
from pydantic import BaseModel
import uvicorn

# =============================================================================
# Configuration
# =============================================================================
SECRET_KEY = os.environ.get("SECRET_KEY", "change-me-in-production")
ALGORITHM = "HS256"
TOKEN_EXPIRE_MINUTES = 60

# Test credentials - override via environment variables
TEST_USERNAME = os.environ.get("TEST_USERNAME", "admin")
TEST_PASSWORD = os.environ.get("TEST_PASSWORD", "change-me")

# =============================================================================
# Logging
# =============================================================================
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    datefmt="%H:%M:%S"
)
logger = logging.getLogger(__name__)

# =============================================================================
# FastAPI App
# =============================================================================
app = FastAPI(title="LoRa WiFi Bridge Test Server")
security = HTTPBearer(auto_error=False)

# Connected WebSocket clients
connected_clients: list[WebSocket] = []

# =============================================================================
# Models
# =============================================================================
class AuthRequest(BaseModel):
    username: str
    password: str

class AuthResponse(BaseModel):
    token: str

class SensorPayload(BaseModel):
    temp: Optional[float] = None
    humidity: Optional[float] = None
    battery: Optional[int] = None

class SensorData(BaseModel):
    gw: str
    src: str
    rssi: int
    snr: int
    type: str
    payload: SensorPayload

# =============================================================================
# JWT Helpers
# =============================================================================
def create_token(username: str) -> str:
    expire = datetime.utcnow() + timedelta(minutes=TOKEN_EXPIRE_MINUTES)
    payload = {"sub": username, "exp": expire}
    return jwt.encode(payload, SECRET_KEY, algorithm=ALGORITHM)

def verify_token(credentials: HTTPAuthorizationCredentials = Depends(security)) -> str:
    if credentials is None:
        raise HTTPException(status_code=401, detail="Missing authorization")
    try:
        payload = jwt.decode(credentials.credentials, SECRET_KEY, algorithms=[ALGORITHM])
        return payload.get("sub")
    except JWTError:
        raise HTTPException(status_code=401, detail="Invalid token")

def verify_ws_token(token: str) -> bool:
    """Verify JWT token from WebSocket message"""
    if not token:
        return False
    try:
        jwt.decode(token, SECRET_KEY, algorithms=[ALGORITHM])
        return True
    except JWTError:
        return False

# =============================================================================
# HTTP Endpoints
# =============================================================================
@app.post("/api/auth/login")
async def login(auth: AuthRequest):
    """Authenticate and return JWT token"""
    logger.info(f"Auth request: user={auth.username}")

    if auth.username == TEST_USERNAME and auth.password == TEST_PASSWORD:
        token = create_token(auth.username)
        logger.info(f"Auth success: token={token[:20]}...")
        # Use Response with Content-Length (not chunked) for ESP32 compatibility
        return Response(
            content=json.dumps({"token": token}),
            media_type="application/json"
        )

    logger.warning(f"Auth failed: invalid credentials")
    raise HTTPException(status_code=401, detail="Invalid credentials")

@app.post("/api/sensor/")
async def receive_sensor_data(data: SensorData, user: str = Depends(verify_token)):
    """Receive sensor data from gateway (HTTP fallback)"""
    try:
        logger.info(f"Sensor data from {data.gw}: src={data.src} type={data.type} RSSI={data.rssi}")

        if data.type == "HTU21D" and data.payload.temp is not None:
            logger.info(f"  -> Temp={data.payload.temp:.1f}C Hum={data.payload.humidity:.0f}%")
        elif data.type == "DOOR":
            logger.info(f"  -> Door sensor, battery={data.payload.battery}")
        else:
            logger.info(f"  -> Payload: {data.payload}")

        # Broadcast to WebSocket clients (non-blocking)
        if connected_clients:
            ws_msg = {
                "type": "sensor",
                "timestamp": datetime.utcnow().isoformat(),
                "data": data.model_dump()
            }
            await broadcast_ws(ws_msg)

    except Exception as e:
        logger.error(f"Error processing sensor data: {e}")

    # Use Response with Content-Length (not chunked) for ESP32 compatibility
    return Response(
        content=json.dumps({"status": "ok"}),
        media_type="application/json"
    )

@app.get("/health")
async def health():
    """Health check endpoint"""
    return {"status": "ok", "clients": len(connected_clients)}

class CmdRequest(BaseModel):
    """Command request from API

    Format: {"cmdId":"xxx", "target":"XX", "params":[msg_id, data...]}
    - params[0] = msg_id (command type from rf_messages.h)
    - params[1+] = command-specific data

    Examples:
    - Bridge ping:    {"target":"00", "params":[32]}           # 0x20 = HEARTBEAT
    - Slave LED on:   {"target":"03", "params":[16, 0, 1]}     # 0x10 = LED_CTRL
    - Slave reboot:   {"target":"03", "params":[17, 0]}        # 0x11 = REBOOT
    """
    cmdId: str = None           # Auto-generated if not provided
    target: str = "00"          # "00" = bridge, "XX" = slave address (hex)
    params: list                # RF payload: [msg_id, data...] (required)

@app.post("/api/cmd")
async def send_command(req: CmdRequest):
    """Send command to bridge/slave via WebSocket"""
    import uuid

    # Validate params has at least msg_id
    if not req.params or len(req.params) == 0:
        raise HTTPException(status_code=400, detail="params must contain at least msg_id")

    # Auto-generate cmdId if not provided
    cmd_id = req.cmdId or str(uuid.uuid4())[:8]

    cmd = {
        "cmdId": cmd_id,
        "target": req.target,
        "params": req.params
    }
    logger.info(f"[CMD] Sending to {len(connected_clients)} clients: {cmd}")
    await broadcast_ws(cmd)
    return {"status": "ok", "cmdId": cmd_id, "clients": len(connected_clients)}

@app.post("/api/cmd/test")
async def send_test_command():
    """Send test ping command to bridge (HEARTBEAT msg_id=0x20)"""
    import uuid
    cmd_id = str(uuid.uuid4())[:8]
    cmd = {"cmdId": cmd_id, "target": "00", "params": [0x20]}  # HEARTBEAT
    logger.info(f"[CMD] Test ping to {len(connected_clients)} clients: {cmd}")
    await broadcast_ws(cmd)
    return {"status": "ok", "cmdId": cmd_id, "clients": len(connected_clients)}

# =============================================================================
# WebSocket
# =============================================================================
@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    """WebSocket endpoint for real-time communication"""
    await websocket.accept()
    connected_clients.append(websocket)
    client_addr = f"{websocket.client.host}:{websocket.client.port}"
    logger.info(f"[WS] ===== CONNECTED: {client_addr} (total: {len(connected_clients)}) =====")

    msg_count = 0
    try:
        while True:
            logger.info(f"[WS] Waiting for message (received so far: {msg_count})...")
            data = await websocket.receive_text()
            msg_count += 1
            logger.info(f"[WS] ===== MESSAGE #{msg_count} RECEIVED =====")
            logger.info(f"[WS] Raw data ({len(data)} bytes): {data}")

            try:
                msg = json.loads(data)

                # Validate token from message
                token = msg.get("token", "")
                if not verify_ws_token(token):
                    logger.warning(f"[WS] Invalid token, closing connection")
                    await websocket.close(code=4001, reason="Invalid token")
                    break

                msg_type = msg.get("type", "unknown")
                gw = msg.get("gw", "??")
                src = msg.get("src", "??")
                rssi = msg.get("rssi", 0)
                snr = msg.get("snr", 0)
                payload = msg.get("payload", {})

                logger.info(f"[WS] Parsed: gw={gw} src={src} type={msg_type} rssi={rssi} snr={snr}")

                # Handle different message types from firmware
                if msg_type == "HTU21D":
                    temp = payload.get("t", 0)
                    hum = payload.get("h", 0)
                    bat = payload.get("bat", 0)
                    logger.info(f"[WS] SENSOR: gw={gw} src={src} temp={temp:.1f}C hum={hum:.1f}% bat={bat:.2f}V rssi={rssi} snr={snr}")

                elif msg_type == "SENSOR_EVENT":
                    sensor_id = payload.get("sensor", 0)
                    state = payload.get("state", 0)
                    state_str = "ACTIVE" if state else "INACTIVE"
                    logger.info(f"[WS] SENSOR_EVENT: gw={gw} src={src} sensor=PC{sensor_id} state={state_str} rssi={rssi} snr={snr}")

                elif msg_type == "DEV_BOOT":
                    battery = payload.get("battery", 0)
                    bat_str = "CRIT" if battery == 0 else ("LOW" if battery == 1 else "OK")
                    logger.info(f"[WS] DEV_BOOT: gw={gw} src={src} battery={bat_str} rssi={rssi} snr={snr}")

                elif msg_type == "HEARTBEAT":
                    logger.info(f"[WS] HEARTBEAT from gw={gw}")

                else:
                    logger.info(f"[WS] UNKNOWN type: {msg_type}")

            except json.JSONDecodeError as e:
                logger.warning(f"[WS] Invalid JSON: {e} - data: {data}")

            logger.info(f"[WS] ===== MESSAGE #{msg_count} PROCESSED =====")

    except WebSocketDisconnect:
        pass
    finally:
        if websocket in connected_clients:
            connected_clients.remove(websocket)
        logger.info(f"[WS] ===== DISCONNECTED: {client_addr} (total: {len(connected_clients)}) =====")

async def broadcast_ws(message: dict):
    """Broadcast message to all connected WebSocket clients"""
    if not connected_clients:
        return

    text = json.dumps(message)
    for client in connected_clients.copy():
        try:
            await client.send_text(text)
        except Exception:
            connected_clients.remove(client)

# =============================================================================
# SSL Certificate Generation
# =============================================================================
def generate_self_signed_cert():
    """Generate self-signed certificate for testing"""
    try:
        from cryptography import x509
        from cryptography.x509.oid import NameOID
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import rsa
    except ImportError:
        logger.error("cryptography package required for SSL. Run: pip install cryptography")
        return None, None

    # Generate key
    key = rsa.generate_private_key(public_exponent=65537, key_size=2048)

    # Generate certificate
    subject = issuer = x509.Name([
        x509.NameAttribute(NameOID.COMMON_NAME, "localhost"),
    ])

    cert = (
        x509.CertificateBuilder()
        .subject_name(subject)
        .issuer_name(issuer)
        .public_key(key.public_key())
        .serial_number(x509.random_serial_number())
        .not_valid_before(datetime.utcnow())
        .not_valid_after(datetime.utcnow() + timedelta(days=365))
        .add_extension(
            x509.SubjectAlternativeName([
                x509.DNSName("localhost"),
                x509.IPAddress(ipaddress.IPv4Address("127.0.0.1")),
            ]),
            critical=False,
        )
        .sign(key, hashes.SHA256())
    )

    # Write to temp files
    cert_path = os.path.join(tempfile.gettempdir(), "test_cert.pem")
    key_path = os.path.join(tempfile.gettempdir(), "test_key.pem")

    with open(cert_path, "wb") as f:
        f.write(cert.public_bytes(serialization.Encoding.PEM))

    with open(key_path, "wb") as f:
        f.write(key.private_bytes(
            serialization.Encoding.PEM,
            serialization.PrivateFormat.TraditionalOpenSSL,
            serialization.NoEncryption()
        ))

    logger.info(f"Generated self-signed certificate: {cert_path}")
    return cert_path, key_path

# =============================================================================
# Main
# =============================================================================
def main():
    parser = argparse.ArgumentParser(description="LoRa WiFi Bridge Test Server")
    parser.add_argument("--port", type=int, default=8080, help="Port (default: 8080, or 443 with --ssl)")
    parser.add_argument("--ssl", action="store_true", help="Enable HTTPS with self-signed cert")
    parser.add_argument("--host", default="0.0.0.0", help="Bind address (default: 0.0.0.0)")
    args = parser.parse_args()

    if args.ssl:
        import ipaddress  # Needed for certificate generation
        globals()['ipaddress'] = ipaddress

        # Default to 443 for SSL if port not explicitly set
        port = args.port if args.port != 8080 else 443

        cert_path, key_path = generate_self_signed_cert()
        if cert_path and key_path:
            logger.info(f"Starting HTTPS server on {args.host}:{port}")
            uvicorn.run(
                app,
                host=args.host,
                port=port,
                ssl_certfile=cert_path,
                ssl_keyfile=key_path
            )
        else:
            logger.error("Failed to generate SSL certificate")
    else:
        logger.info(f"Starting HTTP server on {args.host}:{args.port}")
        uvicorn.run(app, host=args.host, port=args.port)

if __name__ == "__main__":
    main()
