#!/usr/bin/env python3
"""
Settings Tool - PC utility for managing LoRa WiFi Bridge device via USB CDC text protocol

Protocol:
    GET              - Returns JSON with current settings
    SET <json>       - Updates settings from JSON, saves to EEPROM
    REBOOT           - Reboots the device

Responses:
    OK               - Command succeeded
    ERROR:<code>     - Command failed
    <json>           - GET response with settings JSON

Usage:
    python settings_tool.py -p PORT get                        # Read settings (JSON)
    python settings_tool.py -p PORT set -f FILE                # Write settings from JSON file
    python settings_tool.py -p PORT set -j '{"id":42}'         # Write settings from JSON string
    python settings_tool.py -p PORT reboot                     # Reboot device
    python settings_tool.py psk generate -o FILE               # Generate PSK (local only)

Examples:
    python settings_tool.py -p COM17 get
    python settings_tool.py -p COM17 set -f settings.json
    python settings_tool.py -p COM17 set -j '{"name":"MyDevice","id":42}'
    python settings_tool.py -p COM17 reboot
"""

import json
import sys
import argparse
import secrets
from pathlib import Path

try:
    import serial
except ImportError:
    print("ERROR: pyserial not installed. Run: pip install pyserial")
    sys.exit(1)


def send_command(port: str, command: str, timeout: float = 5.0) -> str:
    """Send text command and receive response"""
    with serial.Serial(port, 115200, timeout=timeout) as ser:
        # Clear buffers
        ser.reset_input_buffer()
        ser.reset_output_buffer()

        # Send command with CRLF
        cmd_bytes = (command + '\r\n').encode('utf-8')
        ser.write(cmd_bytes)
        ser.flush()

        # Read response line
        response = ser.readline().decode('utf-8', errors='replace').strip()
        return response


def cmd_get(port: str) -> bool:
    """Read settings from device"""
    print(f"Reading settings from {port}...")

    try:
        response = send_command(port, "GET")

        if response.startswith("ERROR:"):
            print(f"ERROR: {response}")
            return False

        # Try to parse as JSON
        try:
            settings = json.loads(response)
            print("Settings read successfully:")
            print(json.dumps(settings, indent=2))
            return True
        except json.JSONDecodeError:
            print(f"Invalid JSON response: {response}")
            return False

    except Exception as e:
        print(f"ERROR: {e}")
        return False


def cmd_set(port: str, json_data: str) -> bool:
    """Write settings to device"""
    print(f"Writing settings to {port}...")

    # Validate JSON
    try:
        settings = json.loads(json_data)
    except json.JSONDecodeError as e:
        print(f"ERROR: Invalid JSON: {e}")
        return False

    # Convert to compact JSON
    compact_json = json.dumps(settings, separators=(',', ':'))
    print(f"Sending: SET {compact_json}")
    print(f"Fields: {', '.join(settings.keys())}")

    try:
        response = send_command(port, f"SET {compact_json}")

        if response == "OK":
            print("Settings saved successfully")
            return True
        elif response.startswith("ERROR:"):
            print(f"Failed: {response}")
            return False
        else:
            print(f"Unexpected response: {response}")
            return False

    except Exception as e:
        print(f"ERROR: {e}")
        return False


def cmd_set_file(port: str, file_path: Path) -> bool:
    """Write settings from JSON file"""
    if not file_path.exists():
        print(f"ERROR: File not found: {file_path}")
        return False

    with open(file_path, 'r', encoding='utf-8') as f:
        json_data = f.read()

    return cmd_set(port, json_data)


def cmd_reboot(port: str) -> bool:
    """Reboot device"""
    print(f"Rebooting device on {port}...")

    try:
        response = send_command(port, "REBOOT", timeout=2.0)

        if response == "OK":
            print("Device is rebooting...")
            return True
        elif response.startswith("ERROR:"):
            print(f"Failed: {response}")
            return False
        else:
            # Device might have rebooted before sending response
            print("Reboot command sent (device may have rebooted)")
            return True

    except Exception as e:
        # Timeout is expected if device reboots immediately
        print("Reboot command sent (device rebooting)")
        return True


def cmd_psk_generate(output_file: Path) -> bool:
    """Generate random PSK and save to JSON file"""
    # Generate random 16-byte PSK (AES-128)
    psk_bytes = secrets.token_bytes(16)
    psk_hex = psk_bytes.hex().upper()

    print("=== Generate PSK ===")
    print(f"Output: {output_file}")

    # Create output directory if needed
    output_file.parent.mkdir(parents=True, exist_ok=True)

    # Create JSON structure
    from datetime import datetime
    psk_json = {
        "_comment": f"Generated: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')} | KEEP SECURE",
        "psk": psk_hex
    }

    # Write to JSON file
    with open(output_file, 'w', encoding='utf-8') as f:
        json.dump(psk_json, f, indent=2)
        f.write('\n')

    print(f"PSK: {psk_hex}")
    print(f"Saved to: {output_file}")
    print("\nIMPORTANT: Keep this file secure!")
    print(f"\nTo write PSK to device (when ATECC608 ready):")
    print(f"  python settings_tool.py -p <PORT> set -j '{{\"psk\":\"{psk_hex}\"}}'")

    return True


def main():
    parser = argparse.ArgumentParser(
        description='LoRa WiFi Bridge Settings Tool (Text Protocol)',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  python settings_tool.py -p COM17 get
  python settings_tool.py -p COM17 set -f settings.json
  python settings_tool.py -p COM17 set -j '{"name":"MyDevice","id":42}'
  python settings_tool.py -p COM17 reboot
  python settings_tool.py psk generate -o psk.json
        """)

    # Global arguments
    parser.add_argument('-p', '--port', type=str, required=False,
                       help='Serial port (e.g., COM17, /dev/ttyACM0)')

    subparsers = parser.add_subparsers(dest='command', help='Command', required=True)

    # GET command
    subparsers.add_parser('get', help='Read settings from device')

    # SET command
    set_parser = subparsers.add_parser('set', help='Write settings to device')
    set_group = set_parser.add_mutually_exclusive_group(required=True)
    set_group.add_argument('-f', '--file', type=Path, help='JSON settings file')
    set_group.add_argument('-j', '--json', type=str, help='JSON string')

    # REBOOT command
    subparsers.add_parser('reboot', help='Reboot device')

    # PSK commands
    psk_parser = subparsers.add_parser('psk', help='PSK operations')
    psk_sub = psk_parser.add_subparsers(dest='psk_cmd', required=True)
    psk_gen = psk_sub.add_parser('generate', help='Generate random PSK')
    psk_gen.add_argument('-o', '--output', type=Path, required=True, help='Output file')

    args = parser.parse_args()

    # Check if port is required
    requires_port = args.command in ['get', 'set', 'reboot']
    if requires_port and not args.port:
        print(f"ERROR: -p/--port is required for '{args.command}' command")
        sys.exit(1)

    try:
        if args.command == 'get':
            success = cmd_get(args.port)

        elif args.command == 'set':
            if args.file:
                success = cmd_set_file(args.port, args.file)
            else:
                success = cmd_set(args.port, args.json)

        elif args.command == 'reboot':
            success = cmd_reboot(args.port)

        elif args.command == 'psk':
            if args.psk_cmd == 'generate':
                success = cmd_psk_generate(args.output)
            else:
                success = False

        else:
            print(f"ERROR: Unknown command: {args.command}")
            success = False

        sys.exit(0 if success else 1)

    except KeyboardInterrupt:
        print("\nAborted")
        sys.exit(1)
    except Exception as e:
        print(f"ERROR: {e}")
        sys.exit(1)


if __name__ == "__main__":
    main()
