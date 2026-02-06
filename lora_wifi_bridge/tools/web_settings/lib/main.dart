import 'dart:async';
import 'dart:convert';
import 'package:flutter/material.dart';
import 'serial_cdc_service.dart' hide Navigator;
import 'web_apis/web_file_api.dart';

// App version
const String kAppVersion = '2.3.0';

// Hardware types
const int kHardwareTypeGateway = 1;
const int kHardwareTypeRemote = 2;

// Validation limits
const int kMaxDeviceId = 65535;
const int kMaxNameLength = 63;
const int kMaxWifiSsidLength = 31;
const int kMaxWifiPasswordLength = 63;
const int kMaxApiHostLength = 63;
const int kMaxGatewayNameLength = 31;
const int kMaxApiUsernameLength = 32;
const int kMaxApiPasswordLength = 32;
const int kMaxRfAddress = 254;
const int kMinRfAddress = 1;
const int kMaxTxTempInterval = 1440;
const int kMaxPort = 65535;
const int kPskHexLength = 32;
const List<int> kValidTxPowers = [10, 14, 17, 20, 22];

// Default values
const int kDefaultWifiTimeout = 30;
const int kDefaultApiPort = 8080;

// Timeouts
const int kConnectionTimeoutSeconds = 8;
const int kSnackBarDurationSeconds = 2;
const int kRebootDelayMs = 500;

// UI
const double kMaxContentWidth = 800;

void main() {
  runApp(const MyApp());
}

class MyApp extends StatelessWidget {
  const MyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'LoRa WiFi Bridge Settings',
      theme: ThemeData(
        colorScheme: ColorScheme.fromSeed(seedColor: Colors.blue),
        useMaterial3: true,
      ),
      home: const SettingsPage(),
    );
  }
}

class SettingsPage extends StatefulWidget {
  const SettingsPage({super.key});

  @override
  State<SettingsPage> createState() => _SettingsPageState();
}

class _SettingsPageState extends State<SettingsPage> {
  final SerialCdcService _cdcService = SerialCdcService();

  // Controllers for text fields
  final TextEditingController _idController = TextEditingController();
  final TextEditingController _nameController = TextEditingController();
  final TextEditingController _wifiSsidController = TextEditingController();
  final TextEditingController _wifiPasswordController = TextEditingController();
  final TextEditingController _wifiTimeoutController = TextEditingController();
  final TextEditingController _apiHostController = TextEditingController();
  final TextEditingController _apiPortController = TextEditingController();
  final TextEditingController _apiUsernameController = TextEditingController();
  final TextEditingController _apiPasswordController = TextEditingController();
  final TextEditingController _rfDeviceAddressController = TextEditingController();
  final TextEditingController _rfMasterAddressController = TextEditingController();
  final TextEditingController _rfTxPowerController = TextEditingController();
  final TextEditingController _gatewayNameController = TextEditingController();
  final TextEditingController _txTempIntervalController = TextEditingController();

  bool _isConnected = false;
  bool _isLoading = false;
  int _hardwareType = kHardwareTypeGateway; // 1 = Gateway (WiFi), 2 or 3 = Remote
  String _version = ''; // Firmware version

  // Store original values read from device to detect changes
  Map<String, dynamic> _originalSettings = {};

  // Password visibility toggles
  bool _passwordVisible = false;
  bool _apiPasswordVisible = false;

  @override
  void initState() {
    super.initState();
    // Logs are now printed to terminal instead of UI
    _cdcService.logStream.listen((log) {
      print(log);
    });
  }

  @override
  void dispose() {
    _idController.dispose();
    _nameController.dispose();
    _wifiSsidController.dispose();
    _wifiPasswordController.dispose();
    _wifiTimeoutController.dispose();
    _apiHostController.dispose();
    _apiPortController.dispose();
    _apiUsernameController.dispose();
    _apiPasswordController.dispose();
    _rfDeviceAddressController.dispose();
    _rfMasterAddressController.dispose();
    _rfTxPowerController.dispose();
    _gatewayNameController.dispose();
    _txTempIntervalController.dispose();
    _cdcService.dispose();
    super.dispose();
  }

  Future<void> _connectSerial() async {
    setState(() {
      _isLoading = true;
    });

    final success = await _cdcService.connect();

    if (success) {
      _showSnackBar('Connected! Reading settings...', Colors.blue);

      // Auto-read settings after connection
      try {
        final settings = await _cdcService.readSettings().timeout(
          const Duration(seconds: kConnectionTimeoutSeconds),
          onTimeout: () {
            throw TimeoutException('Device did not respond within $kConnectionTimeoutSeconds seconds');
          },
        );

        // Detect hardware type based on actual presence of fields in JSON
        // If wifi_ssid exists, it's type 1 (Gateway), otherwise type 2 (Remote)
        _hardwareType = settings.containsKey('wifi_ssid') ? 1 : 2;

        // Get firmware version
        _version = settings['version']?.toString() ?? '';

        // Populate text fields
        _idController.text = settings['id']?.toString() ?? '';
        _nameController.text = settings['name']?.toString() ?? '';

        // Only populate WiFi/API fields if present in response
        if (settings.containsKey('wifi_ssid')) {
          _wifiSsidController.text = settings['wifi_ssid']?.toString() ?? '';
          _wifiPasswordController.text = settings['wifi_password']?.toString() ?? '';
          _wifiTimeoutController.text = settings['wifi_connect_timeout_s']?.toString() ?? '';
          _apiHostController.text = settings['api_host']?.toString() ?? '';
          _apiPortController.text = settings['api_port']?.toString() ?? '';
          _apiUsernameController.text = settings['api_username']?.toString() ?? '';
          _apiPasswordController.text = settings['api_password']?.toString() ?? '';
          _gatewayNameController.text = settings['gateway_name']?.toString() ?? '';
        }

        // RF fields
        _rfDeviceAddressController.text = settings['rf_device_address']?.toString() ?? '';
        _rfMasterAddressController.text = settings['rf_master_address']?.toString() ?? '';
        // Support both rf_tx_power_level (new) and rf_tx_power_dbm (old firmware)
        _rfTxPowerController.text = (settings['rf_tx_power_level'] ?? settings['rf_tx_power_dbm'])?.toString() ?? '';

        // TX Temp Interval (all hardware types)
        _txTempIntervalController.text = settings['tx_temp_interval_min']?.toString() ?? '0';

        // Store original settings for change detection
        _originalSettings = Map<String, dynamic>.from(settings);

        setState(() {
          _isConnected = true;
          _isLoading = false;
        });

        final hwType = _hardwareType == 1 ? 'Master/Gateway (WiFi)' : 'Remote/Slave (no WiFi)';
        _showSnackBar('Connected! Hardware: $hwType', Colors.green);
      } catch (e) {
        // Timeout or error reading settings - disconnect and release port
        await _cdcService.disconnect();
        setState(() {
          _isConnected = false;
          _isLoading = false;
        });
        if (e is TimeoutException) {
          _showSnackBar('Connection timeout: device not responding', Colors.red);
        } else {
          _showSnackBar('Failed to read settings: $e', Colors.red);
        }
        return;
      }
    } else {
      setState(() {
        _isConnected = false;
        _isLoading = false;
      });
      _showSnackBar('Failed to connect', Colors.red);
    }
  }

  Future<void> _disconnectSerial() async {
    await _cdcService.disconnect();
    setState(() {
      _isConnected = false;
    });
    _showSnackBar('Disconnected', Colors.orange);
  }

  Future<void> _rebootDevice() async {
    setState(() {
      _isLoading = true;
    });

    try {
      final success = await _cdcService.reboot();
      if (success) {
        _showSnackBar('Device is rebooting...', Colors.blue);
        // Disconnect after reboot command
        await Future.delayed(const Duration(milliseconds: kRebootDelayMs));
        await _cdcService.disconnect();
        setState(() {
          _isConnected = false;
        });
      } else {
        _showSnackBar('Reboot failed', Colors.red);
      }
    } catch (e) {
      _showSnackBar('Error: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _readSettings() async {
    setState(() {
      _isLoading = true;
    });

    try {
      final settings = await _cdcService.readSettings();

      // Detect hardware type from field presence (same logic as _connectSerial)
      // If wifi_ssid exists, it's type 1 (Gateway), otherwise type 2 (Remote)
      _hardwareType = settings.containsKey('wifi_ssid') ? 1 : 2;

      // Populate common fields
      _idController.text = settings['id']?.toString() ?? '';
      _nameController.text = settings['name']?.toString() ?? '';

      // Only populate WiFi/API fields if present in response (Gateway)
      if (settings.containsKey('wifi_ssid')) {
        _wifiSsidController.text = settings['wifi_ssid']?.toString() ?? '';
        _wifiPasswordController.text = settings['wifi_password']?.toString() ?? '';
        _wifiTimeoutController.text = settings['wifi_connect_timeout_s']?.toString() ?? '';
        _apiHostController.text = settings['api_host']?.toString() ?? '';
        _apiPortController.text = settings['api_port']?.toString() ?? '';
        _apiUsernameController.text = settings['api_username']?.toString() ?? '';
        _apiPasswordController.text = settings['api_password']?.toString() ?? '';
        _gatewayNameController.text = settings['gateway_name']?.toString() ?? '';
      }

      // RF fields
      _rfDeviceAddressController.text = settings['rf_device_address']?.toString() ?? '';
      _rfMasterAddressController.text = settings['rf_master_address']?.toString() ?? '';
      // Support both rf_tx_power_level (new) and rf_tx_power_dbm (old firmware)
      _rfTxPowerController.text = (settings['rf_tx_power_level'] ?? settings['rf_tx_power_dbm'])?.toString() ?? '';

      // TX Temp Interval (all hardware types)
      _txTempIntervalController.text = settings['tx_temp_interval_min']?.toString() ?? '0';

      // Store original settings for change detection
      _originalSettings = Map<String, dynamic>.from(settings);

      final wifiStatus = _hardwareType == 1 ? 'WiFi supported' : 'WiFi not supported';
      _showSnackBar('Settings read successfully! ($wifiStatus)', Colors.green);
    } catch (e) {
      _showSnackBar('Error reading settings: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _writeSettings() async {
    setState(() {
      _isLoading = true;
    });

    try {
      // Validate device_id
      final deviceId = int.tryParse(_idController.text) ?? 0;
      if (deviceId < 0 || deviceId > kMaxDeviceId) {
        _showSnackBar('Device ID must be between 0 and $kMaxDeviceId', Colors.red);
        setState(() {
          _isLoading = false;
        });
        return;
      }

      // Validate device_name
      if (_nameController.text.length > kMaxNameLength) {
        _showSnackBar('Device Name must be max $kMaxNameLength characters', Colors.red);
        setState(() {
          _isLoading = false;
        });
        return;
      }

      // Validate RF device address
      final rfDeviceAddress = int.tryParse(_rfDeviceAddressController.text) ?? kMinRfAddress;
      if (rfDeviceAddress < kMinRfAddress || rfDeviceAddress > kMaxRfAddress) {
        _showSnackBar('RF Device Address must be between $kMinRfAddress and $kMaxRfAddress', Colors.red);
        setState(() {
          _isLoading = false;
        });
        return;
      }

      // Validate RF master address if Remote (hardware_type 2 or 3)
      if (_hardwareType != kHardwareTypeGateway) {
        final rfMasterAddress = int.tryParse(_rfMasterAddressController.text) ?? 0;
        if (rfMasterAddress < 0 || rfMasterAddress > kMaxRfAddress) {
          _showSnackBar('RF Master Address must be between 0 and $kMaxRfAddress', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
      }

      // Validate RF TX power level
      final rfTxPowerLevel = int.tryParse(_rfTxPowerController.text) ?? kValidTxPowers[1];
      if (!kValidTxPowers.contains(rfTxPowerLevel)) {
        _showSnackBar('RF TX Power must be: ${kValidTxPowers.join(", ")} dBm', Colors.red);
        setState(() {
          _isLoading = false;
        });
        return;
      }

      // Validate WiFi/API fields for Gateway
      if (_hardwareType == kHardwareTypeGateway) {
        if (_wifiSsidController.text.length > kMaxWifiSsidLength) {
          _showSnackBar('WiFi SSID must be max $kMaxWifiSsidLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        if (_wifiPasswordController.text.length > kMaxWifiPasswordLength) {
          _showSnackBar('WiFi Password must be max $kMaxWifiPasswordLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        if (_apiHostController.text.length > kMaxApiHostLength) {
          _showSnackBar('API Host must be max $kMaxApiHostLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        final apiPort = int.tryParse(_apiPortController.text) ?? 0;
        if (apiPort < 1 || apiPort > kMaxPort) {
          _showSnackBar('API Port must be between 1 and $kMaxPort', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        final wifiTimeout = int.tryParse(_wifiTimeoutController.text) ?? kDefaultWifiTimeout;
        if (wifiTimeout < 0 || wifiTimeout > kMaxPort) {
          _showSnackBar('WiFi Timeout must be between 0 and $kMaxPort', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        if (_gatewayNameController.text.length > kMaxGatewayNameLength) {
          _showSnackBar('Gateway Name must be max $kMaxGatewayNameLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        if (_apiUsernameController.text.length > kMaxApiUsernameLength) {
          _showSnackBar('API Username must be max $kMaxApiUsernameLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
        if (_apiPasswordController.text.length > kMaxApiPasswordLength) {
          _showSnackBar('API Password must be max $kMaxApiPasswordLength characters', Colors.red);
          setState(() {
            _isLoading = false;
          });
          return;
        }
      }

      // Build current settings map
      final currentSettings = <String, dynamic>{
        'id': deviceId,
        'name': _nameController.text,
        'rf_device_address': rfDeviceAddress,
        'rf_tx_power_level': rfTxPowerLevel,
      };

      // Add type-specific fields based on hardware_type
      if (_hardwareType != kHardwareTypeGateway) {
        // Remote: Add rf_master_address
        currentSettings['rf_master_address'] = int.tryParse(_rfMasterAddressController.text) ?? 0;
      }

      // TX Temp Interval (all hardware types)
      final txTempInterval = int.tryParse(_txTempIntervalController.text) ?? 0;
      if (txTempInterval < 0 || txTempInterval > kMaxTxTempInterval) {
        _showSnackBar('TX Temp Interval must be between 0 and $kMaxTxTempInterval minutes', Colors.red);
        setState(() {
          _isLoading = false;
        });
        return;
      }
      currentSettings['tx_temp_interval_min'] = txTempInterval;

      if (_hardwareType == kHardwareTypeGateway) {
        // Master/Gateway: Add WiFi/API settings and gateway_name
        currentSettings['wifi_ssid'] = _wifiSsidController.text;
        currentSettings['wifi_password'] = _wifiPasswordController.text;
        currentSettings['wifi_connect_timeout_s'] = int.tryParse(_wifiTimeoutController.text) ?? kDefaultWifiTimeout;
        currentSettings['api_host'] = _apiHostController.text;
        currentSettings['api_port'] = int.tryParse(_apiPortController.text) ?? kDefaultApiPort;
        currentSettings['api_username'] = _apiUsernameController.text;
        currentSettings['api_password'] = _apiPasswordController.text;
        currentSettings['gateway_name'] = _gatewayNameController.text;
      }

      // Build delta: only keys that have changed
      final changedSettings = <String, dynamic>{};
      for (final entry in currentSettings.entries) {
        final key = entry.key;
        final newValue = entry.value;

        // Special handling for rf_tx_power_level (firmware may use rf_tx_power_dbm)
        dynamic originalValue;
        if (key == 'rf_tx_power_level') {
          originalValue = _originalSettings['rf_tx_power_level'] ?? _originalSettings['rf_tx_power_dbm'];
        } else {
          originalValue = _originalSettings[key];
        }

        // Compare values (handle type differences: int vs String)
        bool hasChanged = false;
        if (originalValue == null) {
          // For passwords: don't send if empty (they're write-only, not returned by GET)
          if ((key == 'wifi_password' || key == 'api_password') &&
              newValue is String && newValue.isEmpty) {
            hasChanged = false;
          } else {
            hasChanged = true;
          }
        } else if (newValue is int && originalValue is int) {
          hasChanged = newValue != originalValue;
        } else if (newValue is String && originalValue is String) {
          hasChanged = newValue != originalValue;
        } else {
          // Compare as strings for mixed types
          hasChanged = newValue.toString() != originalValue.toString();
        }

        if (hasChanged) {
          changedSettings[key] = newValue;
        }
      }

      // Check if anything changed
      if (changedSettings.isEmpty) {
        _showSnackBar('No changes to write', Colors.orange);
        setState(() {
          _isLoading = false;
        });
        return;
      }

      final success = await _cdcService.writeSettings(changedSettings);

      if (success) {
        // Update original settings with new values
        for (final entry in changedSettings.entries) {
          _originalSettings[entry.key] = entry.value;
        }
        _showSnackBar('Settings written successfully! (${changedSettings.length} fields)', Colors.green);
      } else {
        _showSnackBar('Failed to write settings', Colors.red);
      }
    } catch (e) {
      _showSnackBar('Error writing settings: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  void _showSnackBar(String message, Color color) {
    // Log to terminal instead of UI
    print('[UI] $message');

    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(message),
        backgroundColor: color,
        duration: const Duration(seconds: kSnackBarDurationSeconds),
      ),
    );
  }

  Future<void> _uploadSettingsJson() async {
    setState(() {
      _isLoading = true;
    });

    try {
      // Pick JSON file - Pure Dart API
      final content = await WebFileApi.pickFileAsString(accept: '.json');

      // Parse JSON
      final settings = jsonDecode(content) as Map<String, dynamic>;

      // Update hardware_type if present
      if (settings.containsKey('hardware_type')) {
        _hardwareType = settings['hardware_type'] as int;
      }

      // Populate text fields from JSON
      _idController.text = settings['id']?.toString() ?? '';
      _nameController.text = settings['name']?.toString() ?? '';
      _wifiSsidController.text = settings['wifi_ssid']?.toString() ?? '';
      _wifiPasswordController.text = settings['wifi_password']?.toString() ?? '';
      _wifiTimeoutController.text = settings['wifi_connect_timeout_s']?.toString() ?? '';
      _apiHostController.text = settings['api_host']?.toString() ?? '';
      _apiPortController.text = settings['api_port']?.toString() ?? '';
      _apiUsernameController.text = settings['api_username']?.toString() ?? '';
      _apiPasswordController.text = settings['api_password']?.toString() ?? '';
      _gatewayNameController.text = settings['gateway_name']?.toString() ?? '';
      _rfDeviceAddressController.text = settings['rf_device_address']?.toString() ?? '';
      _rfMasterAddressController.text = settings['rf_master_address']?.toString() ?? '';
      // Support both rf_tx_power_level (new) and rf_tx_power_dbm (old firmware)
      _rfTxPowerController.text = (settings['rf_tx_power_level'] ?? settings['rf_tx_power_dbm'])?.toString() ?? '';
      // TX Temp Interval (all hardware types)
      _txTempIntervalController.text = settings['tx_temp_interval_min']?.toString() ?? '0';

      // Store as original settings for change detection
      _originalSettings = Map<String, dynamic>.from(settings);

      _showSnackBar('Settings loaded from JSON file!', Colors.green);
    } catch (e) {
      _showSnackBar('Error loading JSON: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _uploadPsk() async {
    setState(() {
      _isLoading = true;
    });

    try {
      // Pick PSK file (JSON or TXT) - Pure Dart API
      final content = await WebFileApi.pickFileAsString(accept: '.json,.txt');

      String pskHex = '';

      // Try to parse as JSON first
      try {
        final jsonData = jsonDecode(content) as Map<String, dynamic>;
        if (jsonData.containsKey('psk')) {
          pskHex = jsonData['psk'] as String;
        } else {
          throw Exception('JSON file does not contain "psk" field');
        }
      } catch (jsonError) {
        // If JSON parsing fails, try as plain text

        // Extract hex string (remove comments and whitespace)
        final lines = content.split('\n');
        for (final line in lines) {
          final trimmed = line.trim();
          // Skip empty lines and comments
          if (trimmed.isEmpty || trimmed.startsWith('#')) continue;
          pskHex = trimmed;
          break; // Take first non-comment line
        }
      }

      // Validate PSK format (AES-128)
      if (pskHex.length != kPskHexLength) {
        throw Exception('Invalid PSK length: ${pskHex.length} (expected $kPskHexLength hex characters)');
      }

      // Validate hex characters
      if (!RegExp(r'^[0-9A-Fa-f]+$').hasMatch(pskHex)) {
        throw Exception('PSK contains invalid characters (must be hexadecimal)');
      }

      // Send PSK to device via CDC JSON protocol
      _showSnackBar('Sending PSK to device...', Colors.blue);
      final success = await _cdcService.sendPsk(pskHex);

      if (success) {
        _showSnackBar('PSK written successfully to ATECC608!', Colors.green);
      } else {
        _showSnackBar('Failed to write PSK', Colors.red);
      }
    } catch (e) {
      _showSnackBar('Error loading PSK: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _espFlash() async {
    // Show confirmation dialog
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('ESP32 Bootloader Mode'),
        content: const Text(
          'This will put the ESP32 into firmware download mode.\n\n'
          'After this, you can flash new firmware via UART0 (GPIO0/1) at 115200 bps.\n\n'
          'Do you want to proceed?',
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: const Text('Cancel'),
          ),
          TextButton(
            onPressed: () => Navigator.of(context).pop(true),
            style: TextButton.styleFrom(foregroundColor: Colors.orange),
            child: const Text('Enter Bootloader'),
          ),
        ],
      ),
    );

    if (confirmed != true) return;

    setState(() {
      _isLoading = true;
    });

    try {
      final (success, message) = await _cdcService.espFlash();
      if (success) {
        _showSnackBar(message, Colors.green);
      } else {
        _showSnackBar(message, Colors.red);
      }
    } catch (e) {
      _showSnackBar('Error: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _lockDataZone() async {
    // Show confirmation dialog
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Lock ATECC608 Data Zone'),
        content: const Text(
          'WARNING: This operation is IRREVERSIBLE!\n\n'
          'Locking the data zone enables AES encryption but prevents '
          'any future PSK changes.\n\n'
          'Make sure the PSK is correctly written before locking.\n\n'
          'Do you want to proceed?',
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: const Text('Cancel'),
          ),
          TextButton(
            onPressed: () => Navigator.of(context).pop(true),
            style: TextButton.styleFrom(foregroundColor: Colors.red),
            child: const Text('Lock Data Zone'),
          ),
        ],
      ),
    );

    if (confirmed != true) return;

    setState(() {
      _isLoading = true;
    });

    try {
      final (success, message) = await _cdcService.lockDataZone();
      if (success) {
        _showSnackBar(message, Colors.green);
      } else {
        _showSnackBar(message, Colors.red);
      }
    } catch (e) {
      _showSnackBar('Error: $e', Colors.red);
    } finally {
      setState(() {
        _isLoading = false;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        backgroundColor: Theme.of(context).colorScheme.inversePrimary,
        title: const Text('LoRa WiFi Bridge Settings v$kAppVersion'),
        actions: [
          if (_isConnected)
            Padding(
              padding: const EdgeInsets.all(8.0),
              child: Chip(
                label: const Text('Connected'),
                backgroundColor: Colors.green[100],
                avatar: const Icon(Icons.usb, size: 16),
              ),
            ),
        ],
      ),
      body: SingleChildScrollView(
        padding: const EdgeInsets.all(16.0),
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: kMaxContentWidth),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                  // Connection button (always visible)
                  if (!_isConnected)
                    Center(
                      child: Column(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                          const SizedBox(height: 48),
                          const Icon(Icons.cable, size: 64, color: Colors.grey),
                          const SizedBox(height: 24),
                          const Text(
                            'Connect to Device',
                            style: TextStyle(fontSize: 24, fontWeight: FontWeight.bold),
                          ),
                          const SizedBox(height: 8),
                          const Text(
                            'Click the button below to connect via Serial CDC',
                            style: TextStyle(fontSize: 14, color: Colors.grey),
                          ),
                          const SizedBox(height: 24),
                          SizedBox(
                            width: 250,
                            height: 50,
                            child: ElevatedButton.icon(
                              onPressed: _isLoading ? null : _connectSerial,
                              icon: const Icon(Icons.cable, size: 24),
                              label: const Text(
                                'Connect Serial',
                                style: TextStyle(fontSize: 18),
                              ),
                              style: ElevatedButton.styleFrom(
                                backgroundColor: Colors.blue,
                                foregroundColor: Colors.white,
                              ),
                            ),
                          ),
                          if (_isLoading)
                            const Padding(
                              padding: EdgeInsets.only(top: 24),
                              child: CircularProgressIndicator(),
                            ),
                        ],
                      ),
                    ),

                  // Connected UI
                  if (_isConnected) ...[
                    // Disconnect and Reboot buttons
                    Row(
                      children: [
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _disconnectSerial,
                            icon: const Icon(Icons.close),
                            label: const Text('Disconnect'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.red[100],
                            ),
                          ),
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _rebootDevice,
                            icon: const Icon(Icons.restart_alt),
                            label: const Text('Reboot Device'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.orange[100],
                            ),
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 16),

                    // Action buttons
                    Row(
                      children: [
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _readSettings,
                            icon: const Icon(Icons.download),
                            label: const Text('Read Settings'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.blue[100],
                            ),
                          ),
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _writeSettings,
                            icon: const Icon(Icons.upload),
                            label: const Text('Write Settings'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.green[100],
                            ),
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 8),

                    // File upload buttons
                    Row(
                      children: [
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _uploadSettingsJson,
                            icon: const Icon(Icons.file_upload),
                            label: const Text('Load JSON Settings'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.purple[100],
                            ),
                          ),
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _uploadPsk,
                            icon: const Icon(Icons.vpn_key),
                            label: const Text('Upload PSK'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.amber[100],
                            ),
                          ),
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: ElevatedButton.icon(
                            onPressed: _isLoading ? null : _lockDataZone,
                            icon: const Icon(Icons.lock),
                            label: const Text('Lock Data'),
                            style: ElevatedButton.styleFrom(
                              backgroundColor: Colors.red[100],
                            ),
                          ),
                        ),
                      ],
                    ),
                    // ESP32 Flash button (Gateway only)
                    if (_hardwareType == kHardwareTypeGateway) ...[
                      const SizedBox(height: 8),
                      Row(
                        children: [
                          Expanded(
                            child: ElevatedButton.icon(
                              onPressed: _isLoading ? null : _espFlash,
                              icon: const Icon(Icons.memory),
                              label: const Text('ESP32 Flash Mode'),
                              style: ElevatedButton.styleFrom(
                                backgroundColor: Colors.orange[100],
                              ),
                            ),
                          ),
                        ],
                      ),
                    ],
                    const SizedBox(height: 24),

                    if (_isLoading)
                      const Center(
                        child: CircularProgressIndicator(),
                      ),

                    // Firmware Version (read-only)
                    if (_version.isNotEmpty) ...[
                      Container(
                        padding: const EdgeInsets.all(16),
                        decoration: BoxDecoration(
                          color: Colors.grey[100],
                          borderRadius: BorderRadius.circular(4),
                          border: Border.all(color: Colors.grey[300]!),
                        ),
                        child: Row(
                          children: [
                            const Icon(Icons.info_outline, color: Colors.blue),
                            const SizedBox(width: 12),
                            const Text(
                              'Firmware Version: ',
                              style: TextStyle(fontWeight: FontWeight.w500),
                            ),
                            Text(
                              _version,
                              style: const TextStyle(
                                fontSize: 16,
                                fontWeight: FontWeight.bold,
                                color: Colors.blue,
                              ),
                            ),
                          ],
                        ),
                      ),
                      const SizedBox(height: 16),
                    ],

                    // Settings form
                    const Text(
                      'Device Settings',
                      style: TextStyle(fontSize: 20, fontWeight: FontWeight.bold),
                    ),
                    const SizedBox(height: 16),

                    TextField(
                      controller: _idController,
                      decoration: const InputDecoration(
                        labelText: 'Device ID (0-65535)',
                        border: OutlineInputBorder(),
                        prefixIcon: Icon(Icons.badge),
                      ),
                      keyboardType: TextInputType.number,
                    ),
                    const SizedBox(height: 12),

                    TextField(
                      controller: _nameController,
                      decoration: const InputDecoration(
                        labelText: 'Device Name (max 63 chars)',
                        border: OutlineInputBorder(),
                        prefixIcon: Icon(Icons.label),
                      ),
                      maxLength: 63,
                    ),
                    const SizedBox(height: 16),

                    // WiFi Settings (Gateway only)
                    if (_hardwareType == kHardwareTypeGateway) ...[
                      const Text(
                        'Gateway Settings',
                        style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold),
                      ),
                      const SizedBox(height: 12),

                      TextField(
                        controller: _gatewayNameController,
                        decoration: const InputDecoration(
                          labelText: 'Gateway Name (max 31 chars)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.dns),
                        ),
                        maxLength: 31,
                      ),
                      const SizedBox(height: 16),

                      const Text(
                        'WiFi Settings',
                        style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold),
                      ),
                      const SizedBox(height: 12),

                      TextField(
                        controller: _wifiSsidController,
                        decoration: const InputDecoration(
                          labelText: 'WiFi SSID (max 31 chars)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.wifi),
                        ),
                        maxLength: 31,
                      ),

                      TextField(
                        controller: _wifiPasswordController,
                        decoration: InputDecoration(
                          labelText: 'WiFi Password (max 63 chars)',
                          border: const OutlineInputBorder(),
                          prefixIcon: const Icon(Icons.lock),
                          suffixIcon: IconButton(
                            icon: Icon(
                              _passwordVisible ? Icons.visibility : Icons.visibility_off,
                            ),
                            onPressed: () {
                              setState(() {
                                _passwordVisible = !_passwordVisible;
                              });
                            },
                          ),
                        ),
                        maxLength: 63,
                        obscureText: !_passwordVisible,
                      ),

                      TextField(
                        controller: _wifiTimeoutController,
                        decoration: const InputDecoration(
                          labelText: 'WiFi Connect Timeout (0-65535 s)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.timer),
                        ),
                        keyboardType: TextInputType.number,
                      ),
                      const SizedBox(height: 16),

                      const Text(
                        'API Settings',
                        style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold),
                      ),
                      const SizedBox(height: 12),

                      TextField(
                        controller: _apiHostController,
                        decoration: const InputDecoration(
                          labelText: 'API Host (max 63 chars)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.computer),
                        ),
                        maxLength: 63,
                      ),

                      TextField(
                        controller: _apiPortController,
                        decoration: const InputDecoration(
                          labelText: 'API Port (1-65535)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.settings_input_component),
                        ),
                        keyboardType: TextInputType.number,
                      ),
                      const SizedBox(height: 12),

                      TextField(
                        controller: _apiUsernameController,
                        decoration: const InputDecoration(
                          labelText: 'API Username (max 32 chars)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.person),
                        ),
                        maxLength: 32,
                      ),

                      TextField(
                        controller: _apiPasswordController,
                        decoration: InputDecoration(
                          labelText: 'API Password (max 32 chars)',
                          border: const OutlineInputBorder(),
                          prefixIcon: const Icon(Icons.key),
                          suffixIcon: IconButton(
                            icon: Icon(
                              _apiPasswordVisible ? Icons.visibility : Icons.visibility_off,
                            ),
                            onPressed: () {
                              setState(() {
                                _apiPasswordVisible = !_apiPasswordVisible;
                              });
                            },
                          ),
                        ),
                        maxLength: 32,
                        obscureText: !_apiPasswordVisible,
                      ),
                      const SizedBox(height: 16),
                    ],

                    // Hardware type indicator (Remote)
                    if (_hardwareType != kHardwareTypeGateway)
                      Container(
                        padding: const EdgeInsets.all(12),
                        decoration: BoxDecoration(
                          color: Colors.orange[100],
                          borderRadius: BorderRadius.circular(8),
                          border: Border.all(color: Colors.orange),
                        ),
                        child: const Row(
                          children: [
                            Icon(Icons.info_outline, color: Colors.orange),
                            SizedBox(width: 8),
                            Expanded(
                              child: Text(
                                'This is an RF-only device (no WiFi/API support)',
                                style: TextStyle(color: Colors.black87),
                              ),
                            ),
                          ],
                        ),
                      ),
                    const SizedBox(height: 16),

                    const Text(
                      'RF Settings',
                      style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold),
                    ),
                    const SizedBox(height: 12),

                    TextField(
                      controller: _rfDeviceAddressController,
                      decoration: const InputDecoration(
                        labelText: 'RF Device Address (1-254)',
                        border: OutlineInputBorder(),
                        prefixIcon: Icon(Icons.router),
                      ),
                      keyboardType: TextInputType.number,
                    ),

                    // RF Master Address (Remote only)
                    if (_hardwareType != kHardwareTypeGateway) ...[
                      const SizedBox(height: 12),
                      TextField(
                        controller: _rfMasterAddressController,
                        decoration: const InputDecoration(
                          labelText: 'RF Master Address (0-254)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.hub),
                        ),
                        keyboardType: TextInputType.number,
                      ),
                    ],

                    // TX Temp Interval (all hardware types)
                    ...[
                      const SizedBox(height: 12),
                      TextField(
                        controller: _txTempIntervalController,
                        decoration: const InputDecoration(
                          labelText: 'TX Temp Interval (0-1440 min, 0=disabled)',
                          border: OutlineInputBorder(),
                          prefixIcon: Icon(Icons.thermostat),
                          helperText: 'Temperature reading frequency in minutes',
                        ),
                        keyboardType: TextInputType.number,
                      ),
                    ],

                    const SizedBox(height: 12),
                    TextField(
                      controller: _rfTxPowerController,
                      decoration: const InputDecoration(
                        labelText: 'RF TX Power (10, 14, 17, 20, 22 dBm)',
                        border: OutlineInputBorder(),
                        prefixIcon: Icon(Icons.cell_tower),
                      ),
                      keyboardType: TextInputType.number,
                    ),
                  ],
              ],
            ),
          ),
        ),
      ),
    );
  }
}
