<?php
/**
 * Configuration for SAMD51 Test API Server (File-based, no database)
 */

// Data directory (relative to this file)
define('DATA_DIR', __DIR__ . '/data');

// Token settings
define('TOKEN_LENGTH', 32);
define('TOKEN_EXPIRY_HOURS', 24);

// Max records to keep in sensors.json (prevent file growing forever)
define('MAX_SENSOR_RECORDS', 100);

// Create data directory if it doesn't exist
if (!is_dir(DATA_DIR)) {
    mkdir(DATA_DIR, 0755, true);
}

// CORS headers (allow all for testing)
header('Access-Control-Allow-Origin: *');
header('Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS');
header('Access-Control-Allow-Headers: Content-Type, Authorization');
header('Content-Type: application/json; charset=utf-8');

// Handle preflight requests
if ($_SERVER['REQUEST_METHOD'] === 'OPTIONS') {
    http_response_code(200);
    exit;
}
