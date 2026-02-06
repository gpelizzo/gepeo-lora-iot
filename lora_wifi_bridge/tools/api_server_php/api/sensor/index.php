<?php
/**
 * POST /api/sensor
 *
 * Request:  {"gw":"xxx","src":"yyy","rssi":-50,"snr":8.5,"t":25.5,"h":60,"p":1013}
 * Headers:  Authorization: Bearer <token>
 * Response: {"status":"ok","id":123}
 */

require_once __DIR__ . '/../../db.php';

// Only POST allowed
if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    echo json_encode(['error' => 'Method not allowed']);
    exit;
}

// Validate token (DISABLED FOR TESTING)
// if (!validateToken()) {
//     http_response_code(401);
//     echo json_encode(['error' => 'Unauthorized']);
//     exit;
// }

// Parse JSON body
$input = file_get_contents('php://input');
$data = json_decode($input, true);

if (!$data) {
    http_response_code(400);
    echo json_encode(['error' => 'Invalid JSON']);
    exit;
}

// Build sensor record
$record = [
    'gateway' => $data['gw'] ?? null,
    'source' => $data['src'] ?? null,
    'rssi' => isset($data['rssi']) ? (int)$data['rssi'] : null,
    'snr' => isset($data['snr']) ? (float)$data['snr'] : null,
    'type' => $data['type'] ?? 'UNKNOWN',
    'payload' => $data['payload'] ?? [],
    'raw_json' => $input
];

// Store
$id = addSensorRecord($record);

// Return success
echo json_encode(['status' => 'ok', 'id' => $id]);
