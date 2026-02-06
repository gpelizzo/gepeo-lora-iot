<?php
/**
 * File-based storage (JSON) - No database required
 */

require_once __DIR__ . '/config.php';

/**
 * Read JSON file safely
 */
function readJsonFile(string $filename): array {
    $path = DATA_DIR . '/' . $filename;
    if (!file_exists($path)) {
        return [];
    }
    $content = file_get_contents($path);
    return json_decode($content, true) ?: [];
}

/**
 * Write JSON file safely (with lock)
 */
function writeJsonFile(string $filename, array $data): bool {
    $path = DATA_DIR . '/' . $filename;
    $json = json_encode($data, JSON_PRETTY_PRINT | JSON_UNESCAPED_UNICODE);
    return file_put_contents($path, $json, LOCK_EX) !== false;
}

/**
 * Validate Bearer token from Authorization header
 */
function validateToken(): bool {
    $headers = getallheaders();
    $auth = $headers['Authorization'] ?? '';

    if (!preg_match('/^Bearer\s+(.+)$/i', $auth, $matches)) {
        return false;
    }

    $token = $matches[1];
    $tokens = readJsonFile('tokens.json');

    foreach ($tokens as $t) {
        if ($t['token'] === $token) {
            // Check expiry
            $created = strtotime($t['created_at']);
            $expiry = $created + (TOKEN_EXPIRY_HOURS * 3600);
            if (time() < $expiry) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Generate a random token
 */
function generateToken(): string {
    return bin2hex(random_bytes(TOKEN_LENGTH / 2));
}

/**
 * Add a token to storage
 */
function addToken(string $token, string $username): void {
    $tokens = readJsonFile('tokens.json');

    // Clean expired tokens
    $now = time();
    $tokens = array_filter($tokens, function($t) use ($now) {
        $created = strtotime($t['created_at']);
        return ($now - $created) < (TOKEN_EXPIRY_HOURS * 3600);
    });

    // Add new token
    $tokens[] = [
        'token' => $token,
        'username' => $username,
        'created_at' => date('Y-m-d H:i:s')
    ];

    writeJsonFile('tokens.json', array_values($tokens));
}

/**
 * Add sensor record
 */
function addSensorRecord(array $record): int {
    $sensors = readJsonFile('sensors.json');

    // Generate ID
    $maxId = 0;
    foreach ($sensors as $s) {
        if (isset($s['id']) && $s['id'] > $maxId) {
            $maxId = $s['id'];
        }
    }
    $record['id'] = $maxId + 1;
    $record['received_at'] = date('Y-m-d H:i:s');

    // Add to beginning (newest first)
    array_unshift($sensors, $record);

    // Limit size
    if (count($sensors) > MAX_SENSOR_RECORDS) {
        $sensors = array_slice($sensors, 0, MAX_SENSOR_RECORDS);
    }

    writeJsonFile('sensors.json', $sensors);

    return $record['id'];
}

/**
 * Get sensor records
 */
function getSensorRecords(?string $since = null, int $limit = 50): array {
    $sensors = readJsonFile('sensors.json');

    if ($since) {
        // Filter by timestamp
        $sinceTime = is_numeric($since) ? (int)$since : strtotime($since);
        $sensors = array_filter($sensors, function($s) use ($sinceTime) {
            return strtotime($s['received_at']) > $sinceTime;
        });
    }

    // Already sorted newest first, just limit
    return array_slice(array_values($sensors), 0, $limit);
}

/**
 * Clear all sensor records (restart numbering from 1)
 */
function clearSensorRecords(): void {
    writeJsonFile('sensors.json', []);
}
