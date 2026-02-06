import 'dart:async';
import 'dart:convert';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';
import 'dart:typed_data';

// Serial communication constants
const int kBaudRate = 115200;
const int kDefaultTimeoutMs = 5000;
const int kRebootTimeoutMs = 2000;
const int kProcessDelayMs = 200;
const int kPskHexLength = 32;
const int kNewlineChar = 10; // '\n'

// Web Serial API definitions
extension type SerialPort._(JSObject _) implements JSObject {
  external JSPromise open(JSObject options);
  external JSPromise close();
  external ReadableStream? readable;
  external WritableStream? writable;
}

extension type ReadableStream._(JSObject _) implements JSObject {
  external ReadableStreamDefaultReader getReader();
}

extension type WritableStream._(JSObject _) implements JSObject {
  external WritableStreamDefaultWriter getWriter();
}

extension type ReadableStreamDefaultReader._(JSObject _) implements JSObject {
  external JSPromise read();
  external JSPromise releaseLock();
}

extension type WritableStreamDefaultWriter._(JSObject _) implements JSObject {
  external JSPromise write(JSUint8Array data);
  external JSPromise releaseLock();
}

extension type ReadResult._(JSObject _) implements JSObject {
  external bool get done;
  external JSUint8Array? get value;
}

extension type Serial._(JSObject _) implements JSObject {
  external JSPromise requestPort(JSObject options);
}

extension type Navigator._(JSObject _) implements JSObject {
  external Serial get serial;
}

/// Serial CDC Service using simple text protocol
///
/// Commands:
///   GET              - Returns JSON with current settings
///   SET {json}       - Updates settings from JSON, saves to EEPROM
///   REBOOT           - Reboots the device
///   LOCK_DATA        - Lock ATECC608 data zone (irreversible)
///   ESP_FLASH        - Put ESP32 in bootloader mode (Gateway only)
///
/// Responses:
///   OK               - Command succeeded
///   OK:{status}      - Command succeeded with status
///   ERROR:{code}     - Command failed
///   {json}           - GET response with settings JSON
///
/// All commands terminated by \r\n
class SerialCdcService {
  SerialPort? _port;
  JSObject? _reader;
  JSObject? _writer;
  bool _isConnected = false;

  final StreamController<String> _logController = StreamController<String>.broadcast();
  Stream<String> get logStream => _logController.stream;

  bool get isConnected => _isConnected;

  void _log(String message) {
    _logController.add(message);
  }

  /// Request and connect to Serial port
  Future<bool> connect() async {
    try {
      _log('Requesting Serial port...');

      // Get navigator
      final nav = globalContext['navigator'] as JSObject;
      final navigator = nav as Navigator;

      // Request port without filter to show all available serial ports
      final optionsObj = <String, dynamic>{}.jsify() as JSObject;

      // Request port
      final portPromise = navigator.serial.requestPort(optionsObj);
      _port = (await portPromise.toDart) as SerialPort;

      if (_port == null) {
        _log('No port selected');
        return false;
      }

      _log('Port selected');

      // Open port with baud rate
      final openOptions = <String, dynamic>{
        'baudRate': kBaudRate,
        'dataBits': 8,
        'stopBits': 1,
        'parity': 'none',
        'flowControl': 'none',
      }.jsify() as JSObject;

      await _port!.open(openOptions).toDart;
      _log('Port opened at $kBaudRate baud');

      // Get reader and writer
      final readable = _port!.readable;
      final writable = _port!.writable;

      if (readable != null) {
        _reader = readable.getReader() as JSObject;
        _log('Reader acquired');
      }

      if (writable != null) {
        _writer = writable.getWriter() as JSObject;
        _log('Writer acquired');
      }

      _isConnected = true;
      _log('Connected successfully!');
      return true;

    } catch (e) {
      _log('ERROR connecting: $e');
      _isConnected = false;
      return false;
    }
  }

  /// Disconnect from Serial port
  Future<void> disconnect() async {
    try {
      // Release reader and writer
      if (_reader != null) {
        try {
          final reader = _reader as ReadableStreamDefaultReader;
          reader.releaseLock();  // No await - releaseLock is synchronous
          _log('Reader released');
        } catch (e) {
          _log('Warning: Error releasing reader: $e');
        }
        _reader = null;
      }

      if (_writer != null) {
        try {
          final writer = _writer as WritableStreamDefaultWriter;
          writer.releaseLock();  // No await - releaseLock is synchronous
          _log('Writer released');
        } catch (e) {
          _log('Warning: Error releasing writer: $e');
        }
        _writer = null;
      }

      if (_port != null) {
        try {
          await _port!.close().toDart;
          _log('Port closed');
        } catch (e) {
          _log('Warning: Error closing port: $e');
        }
      }
    } catch (e) {
      _log('ERROR disconnecting: $e');
    } finally {
      _port = null;
      _reader = null;
      _writer = null;
      _isConnected = false;
      _log('Disconnected');
    }
  }

  /// Send text command with CRLF termination
  Future<void> _sendCommand(String command) async {
    if (_writer == null) {
      throw Exception('Port not connected');
    }

    final writer = _writer as WritableStreamDefaultWriter;
    final cmdBytes = utf8.encode('$command\r\n');
    final jsData = Uint8List.fromList(cmdBytes).toJS;
    await writer.write(jsData).toDart;
    _log('TX → $command');
  }

  /// Receive text response (reads until \n or timeout)
  Future<String> _receiveResponse({int timeoutMs = kDefaultTimeoutMs}) async {
    if (_reader == null) {
      throw Exception('Port not connected');
    }

    final reader = _reader as ReadableStreamDefaultReader;
    final stopwatch = Stopwatch()..start();
    final buffer = <int>[];

    while (stopwatch.elapsedMilliseconds < timeoutMs) {
      try {
        final resultPromise = reader.read();
        final resultObj = await resultPromise.toDart;

        if (resultObj == null) {
          _log('Reader returned null - stream cancelled');
          throw Exception('Stream cancelled');
        }

        final result = resultObj as ReadResult;

        if (result.done) {
          _log('Stream closed while reading');
          throw Exception('Stream closed');
        }

        if (result.value != null) {
          final jsArray = result.value!;
          final dartList = jsArray.toDart;
          buffer.addAll(dartList);

          // Check if we have a complete line (ends with \n)
          if (buffer.contains(kNewlineChar)) {
            break;
          }
        }

        await Future.delayed(const Duration(milliseconds: 10));
      } catch (e) {
        _log('Error reading response: $e');
        rethrow;
      }
    }

    if (buffer.isEmpty) {
      throw Exception('Timeout: No response received');
    }

    // Convert to string and trim whitespace (CRLF)
    final response = utf8.decode(buffer).trim();
    _log('RX ← $response');
    return response;
  }

  /// Read settings from device (GET command)
  Future<Map<String, dynamic>> readSettings() async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== READ SETTINGS ===');

    // Send GET command
    await _sendCommand('GET');

    // Wait for device to process
    await Future.delayed(const Duration(milliseconds: kProcessDelayMs ~/ 2));

    // Read response (should be JSON)
    final response = await _receiveResponse();
    _log('[DEBUG RX] $response');

    // Check for error
    if (response.startsWith('ERROR:')) {
      throw Exception('Read failed: $response');
    }

    // Parse JSON response
    try {
      final settings = jsonDecode(response) as Map<String, dynamic>;
      _log('[DEBUG JSON] Parsed ${settings.length} fields: ${settings.keys.join(', ')}');
      // Log each field
      for (final entry in settings.entries) {
        _log('  ${entry.key}: ${entry.value}');
      }
      return settings;
    } catch (e) {
      throw Exception('Invalid JSON response: $response');
    }
  }

  /// Write settings to device (SET command)
  Future<bool> writeSettings(Map<String, dynamic> settings) async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== WRITE SETTINGS ===');

    // Build compact JSON
    final jsonStr = jsonEncode(settings);
    _log('[DEBUG TX] SET $jsonStr');
    _log('[DEBUG JSON] Sending ${settings.length} fields:');
    for (final entry in settings.entries) {
      _log('  ${entry.key}: ${entry.value}');
    }

    // Send SET command with JSON
    await _sendCommand('SET $jsonStr');

    // Wait for device to process and save to EEPROM
    await Future.delayed(const Duration(milliseconds: kProcessDelayMs));

    // Read response
    final response = await _receiveResponse();
    _log('[DEBUG RX] $response');

    if (response == 'OK') {
      _log('Settings written successfully!');
      return true;
    } else if (response.startsWith('ERROR:')) {
      _log('Write failed: $response');
      return false;
    } else {
      _log('Unexpected response: $response');
      return false;
    }
  }

  /// Send PSK to device (SET command with psk field)
  Future<bool> sendPsk(String pskHex) async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== SEND PSK ===');

    // Validate PSK format (AES-128)
    if (pskHex.length != kPskHexLength) {
      throw Exception('PSK must be $kPskHexLength hex characters (${kPskHexLength ~/ 2} bytes)');
    }

    // Validate hex format
    if (!RegExp(r'^[0-9A-Fa-f]+$').hasMatch(pskHex)) {
      throw Exception('PSK must be valid hex string');
    }

    // Build JSON with PSK
    final jsonMap = {'psk': pskHex.toUpperCase()};
    final jsonStr = jsonEncode(jsonMap);
    _log('[DEBUG TX] SET $jsonStr');

    // Send SET command with PSK
    await _sendCommand('SET $jsonStr');

    // Wait for device to process
    await Future.delayed(const Duration(milliseconds: kProcessDelayMs));

    // Read response
    final response = await _receiveResponse();
    _log('[DEBUG RX] $response');

    if (response == 'OK') {
      _log('PSK written successfully!');
      return true;
    } else if (response.startsWith('ERROR:')) {
      _log('PSK write failed: $response');
      return false;
    } else {
      _log('Unexpected response: $response');
      return false;
    }
  }

  /// Lock ATECC608 data zone (LOCK_DATA command)
  /// Returns a tuple of (success, message)
  Future<(bool, String)> lockDataZone() async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== LOCK_DATA ===');
    _log('[DEBUG TX] LOCK_DATA');

    // Send LOCK_DATA command
    await _sendCommand('LOCK_DATA');

    // Wait for device to process
    await Future.delayed(const Duration(milliseconds: kProcessDelayMs));

    // Read response
    final response = await _receiveResponse();
    _log('[DEBUG RX] $response');

    if (response == 'OK:DATA_ZONE_LOCKED') {
      _log('Data zone locked successfully!');
      return (true, 'Data zone locked successfully');
    } else if (response == 'OK:ALREADY_LOCKED') {
      _log('Data zone already locked');
      return (true, 'Data zone already locked');
    } else if (response.startsWith('ERROR:')) {
      _log('Lock failed: $response');
      return (false, response);
    } else {
      _log('Unexpected response: $response');
      return (false, 'Unexpected response: $response');
    }
  }

  /// Put ESP32 in bootloader mode (ESP_FLASH command)
  /// Only available for Gateway (hardware_type = 1)
  Future<(bool, String)> espFlash() async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== ESP_FLASH ===');
    _log('[DEBUG TX] ESP_FLASH');

    // Send ESP_FLASH command
    await _sendCommand('ESP_FLASH');

    // Wait for device to process
    await Future.delayed(const Duration(milliseconds: kProcessDelayMs));

    // Read response
    final response = await _receiveResponse();
    _log('[DEBUG RX] $response');

    if (response == 'OK:ESP32_BOOTLOADER') {
      _log('ESP32 in bootloader mode');
      return (true, 'ESP32 in bootloader mode - Flash via UART0');
    } else if (response.startsWith('ERROR:')) {
      _log('ESP_FLASH failed: $response');
      return (false, response);
    } else {
      _log('Unexpected response: $response');
      return (false, 'Unexpected response: $response');
    }
  }

  /// Reboot device (REBOOT command)
  Future<bool> reboot() async {
    if (!_isConnected) {
      throw Exception('Port not connected');
    }

    _log('=== REBOOT ===');
    _log('[DEBUG TX] REBOOT');

    // Send REBOOT command
    await _sendCommand('REBOOT');

    // Device might reboot before responding, so use short timeout
    try {
      final response = await _receiveResponse(timeoutMs: kRebootTimeoutMs);
      _log('[DEBUG RX] $response');
      if (response == 'OK') {
        _log('Device is rebooting...');
        return true;
      } else if (response.startsWith('ERROR:')) {
        _log('Reboot failed: $response');
        return false;
      }
    } catch (e) {
      // Timeout is expected if device reboots immediately
      _log('[DEBUG] Timeout (device rebooting)');
      return true;
    }

    return true;
  }

  void dispose() {
    _logController.close();
  }
}
