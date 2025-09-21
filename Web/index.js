const readout = document.getElementById('readout');
const connectionStatus = document.getElementById('connectionStatus');

// Open a WebSocket connection to the ESP32 server
const ws = new WebSocket('ws://192.168.4.1:81/');
ws.onopen = () => {
    connectionStatus.textContent = 'connected';
};
ws.onclose = () => {
    connectionStatus.textContent = 'disconnected';
};


function parseMessage(msg) {
    const data = JSON.parse(msg);
    return data['x'] || '0';   
}
ws.onmessage = (e) => readout.textContent = parseMessage(e.data);
