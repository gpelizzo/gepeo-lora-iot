<?php
/**
 * GET /api/records - Get sensor records
 * DELETE /api/records - Clear all records (restart numbering)
 *
 * Query params (GET):
 *   - since: timestamp (ISO 8601 or Unix) - return only records after this time
 *   - limit: max records to return (default 50)
 *
 * Response: [{"id":1,"gateway":"...","received_at":"..."},...]
 */

require_once __DIR__ . '/../../db.php';

$method = $_SERVER['REQUEST_METHOD'];

if ($method === 'GET') {
    // Parse query parameters
    $since = $_GET['since'] ?? null;
    $limit = isset($_GET['limit']) ? min((int)$_GET['limit'], 100) : 50;

    // Get records
    $records = getSensorRecords($since, $limit);

    // Return as JSON array
    echo json_encode($records);

} elseif ($method === 'DELETE') {
    // Clear all records
    clearSensorRecords();
    echo json_encode(['success' => true, 'message' => 'All records cleared']);

} else {
    http_response_code(405);
    echo json_encode(['error' => 'Method not allowed']);
}
