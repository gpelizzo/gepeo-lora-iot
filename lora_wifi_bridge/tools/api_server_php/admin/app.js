/**
 * Bridge Sensor Dashboard - Real-time polling
 */

const API_BASE = '../api';
const POLL_INTERVAL = 2000;  // 2 seconds
const MAX_RECORDS = 100;     // Maximum records to keep in table (rotating buffer)

let lastTimestamp = null;
let knownIds = new Set();

/**
 * Format timestamp for display (date + time)
 */
function formatTime(isoString) {
    const date = new Date(isoString);
    return date.toLocaleString('fr-FR', {
        year: 'numeric',
        month: '2-digit',
        day: '2-digit',
        hour: '2-digit',
        minute: '2-digit',
        second: '2-digit'
    });
}

/**
 * Format payload based on message type
 */
function formatPayload(type, payload) {
    if (!payload || typeof payload !== 'object') {
        return '-';
    }

    switch (type) {
        case 'DOOR':
            const levels = ['CRITICAL', 'LOW', 'OK'];
            const level = levels[payload.battery] || '?';
            const color = payload.battery === 0 ? '#f44' : (payload.battery === 1 ? '#fa0' : '#4a4');
            return `<span style="color:${color}">Battery: ${level}</span>`;

        case 'HTU21D':
            const temp = payload.temp !== undefined ? payload.temp.toFixed(1) + '°C' : '-';
            const hum = payload.humidity !== undefined ? payload.humidity.toFixed(0) + '%' : '-';
            return `${temp} / ${hum}`;

        case 'TEMP':
            return payload.temp !== undefined ? payload.temp.toFixed(1) + '°C' : '-';

        case 'BATTERY':
            const volt = payload.voltage !== undefined ? (payload.voltage / 100).toFixed(2) + 'V' : '';
            const pct = payload.percent !== undefined ? payload.percent + '%' : '';
            return [volt, pct].filter(x => x).join(' / ') || '-';

        case 'HB':
            const uptime = payload.uptime !== undefined ? payload.uptime + 's' : '';
            return uptime || '-';

        default:
            // Fallback: show key=value pairs
            const parts = Object.entries(payload).map(([k, v]) => `${k}=${v}`);
            return parts.length > 0 ? parts.join(', ') : '-';
    }
}

/**
 * Update status indicator
 */
function setStatus(online, text) {
    const indicator = document.getElementById('status-indicator');
    const statusText = document.getElementById('status-text');

    indicator.className = 'indicator ' + (online ? 'online' : 'offline');
    statusText.textContent = text;
}

/**
 * Update stats cards
 */
function updateStats(records) {
    document.getElementById('total-records').textContent = records.length;
}

/**
 * Create table row from record
 */
function createRow(record, isNew = false) {
    const tr = document.createElement('tr');
    if (isNew) {
        tr.className = 'new-row';
    }

    const type = record.type || 'UNKNOWN';
    const payload = record.payload || {};

    tr.innerHTML = `
        <td>${record.id}</td>
        <td>${formatTime(record.received_at)}</td>
        <td>${record.gateway || '-'}</td>
        <td>${record.source || '-'}</td>
        <td>${record.rssi !== null ? record.rssi + ' dBm' : '-'}</td>
        <td>${record.snr !== null ? record.snr.toFixed(1) + ' dB' : '-'}</td>
        <td><span class="msg-type msg-${type.toLowerCase()}">${type}</span></td>
        <td>${formatPayload(type, payload)}</td>
    `;

    return tr;
}

/**
 * Render full table (initial load)
 */
function renderTable(records) {
    const tbody = document.getElementById('data-body');
    tbody.innerHTML = '';

    if (records.length === 0) {
        tbody.innerHTML = '<tr><td colspan="8" class="loading">No data yet</td></tr>';
        return;
    }

    records.forEach(record => {
        knownIds.add(record.id);
        tbody.appendChild(createRow(record));
    });
}

/**
 * Add new records to top of table (rotating buffer: max 100 records)
 */
function addNewRecords(records) {
    const tbody = document.getElementById('data-body');

    // Filter to only truly new records
    const newRecords = records.filter(r => !knownIds.has(r.id));

    if (newRecords.length === 0) {
        return;
    }

    // Sort by ID descending (newest first)
    newRecords.sort((a, b) => b.id - a.id);

    // Add to top of table with highlight
    newRecords.forEach(record => {
        knownIds.add(record.id);
        const row = createRow(record, true);
        tbody.insertBefore(row, tbody.firstChild);
    });

    // Enforce rotating buffer: remove oldest records if we exceed MAX_RECORDS
    const allRows = tbody.querySelectorAll('tr:not(.loading)');
    if (allRows.length > MAX_RECORDS) {
        const rowsToRemove = allRows.length - MAX_RECORDS;
        for (let i = 0; i < rowsToRemove; i++) {
            const oldestRow = allRows[allRows.length - 1 - i];
            // Remove ID from knownIds (ID is in first cell)
            const recordId = parseInt(oldestRow.cells[0].textContent);
            knownIds.delete(recordId);
            // Remove row from table
            oldestRow.remove();
        }
    }

    // Update stats
    const currentRows = tbody.querySelectorAll('tr:not(.loading)');
    document.getElementById('total-records').textContent = currentRows.length;
}

/**
 * Fetch records from API
 */
async function fetchRecords(since = null) {
    let url = `${API_BASE}/records/index.php`;
    if (since) {
        url += `?since=${encodeURIComponent(since)}`;
    }

    const response = await fetch(url);
    if (!response.ok) {
        throw new Error(`HTTP ${response.status}`);
    }

    return response.json();
}

/**
 * Initial load
 */
async function initialLoad() {
    try {
        setStatus(false, 'Loading...');
        const records = await fetchRecords();

        renderTable(records);
        updateStats(records);

        // Set timestamp for polling
        if (records.length > 0) {
            lastTimestamp = records[0].received_at;
        } else {
            lastTimestamp = new Date().toISOString();
        }

        setStatus(true, 'Connected');
        document.getElementById('last-update').textContent =
            'Updated: ' + new Date().toLocaleTimeString();

    } catch (error) {
        console.error('Initial load failed:', error);
        setStatus(false, 'Connection error');
    }
}

/**
 * Poll for new records
 */
async function poll() {
    try {
        const records = await fetchRecords(lastTimestamp);

        if (records.length > 0) {
            addNewRecords(records);
            lastTimestamp = records[0].received_at;
        }

        setStatus(true, 'Connected');
        document.getElementById('last-update').textContent =
            'Updated: ' + new Date().toLocaleTimeString();

    } catch (error) {
        console.error('Poll failed:', error);
        setStatus(false, 'Connection lost');
    }
}

/**
 * Clear log - delete all records and restart numbering
 */
async function clearLog() {
    if (!confirm('Are you sure you want to clear all records? This cannot be undone.')) {
        return;
    }

    const btn = document.getElementById('clear-log-btn');
    btn.disabled = true;
    btn.textContent = 'Clearing...';

    try {
        const response = await fetch(`${API_BASE}/records/index.php`, {
            method: 'DELETE'
        });

        if (!response.ok) {
            throw new Error(`HTTP ${response.status}`);
        }

        // Reset local state
        knownIds.clear();
        lastTimestamp = new Date().toISOString();

        // Reload table
        await initialLoad();

        btn.textContent = 'Cleared!';
        setTimeout(() => {
            btn.textContent = 'Clear Log';
            btn.disabled = false;
        }, 2000);

    } catch (error) {
        console.error('Clear log failed:', error);
        alert('Failed to clear log: ' + error.message);
        btn.textContent = 'Clear Log';
        btn.disabled = false;
    }
}

// Start
document.addEventListener('DOMContentLoaded', () => {
    initialLoad();
    setInterval(poll, POLL_INTERVAL);
});
