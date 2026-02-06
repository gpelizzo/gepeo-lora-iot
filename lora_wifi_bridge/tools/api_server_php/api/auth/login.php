<?php
/**
 * POST /api/auth/login
 *
 * Request:  {"username":"xxx","password":"yyy"}
 * Response: {"token":"abc123..."}
 */

require_once __DIR__ . '/../../db.php';

// Only POST allowed
if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    echo json_encode(['error' => 'Method not allowed']);
    exit;
}

// Parse JSON body
$input = file_get_contents('php://input');
$data = json_decode($input, true);

if (!$data || !isset($data['username']) || !isset($data['password'])) {
    http_response_code(400);
    echo json_encode(['error' => 'Invalid JSON or missing credentials']);
    exit;
}

$username = $data['username'];

// For testing: accept any credentials
// Generate new token
$token = generateToken();

// Store token
addToken($token, $username);

// Return token (compact JSON for embedded devices)
echo json_encode(['token' => $token], JSON_UNESCAPED_SLASHES);
