'use strict';

const http = require('node:http');
const mqtt = require('mqtt');
const { WebSocketServer, WebSocket } = require('ws');

const HOST = process.env.FOG_HOST || '0.0.0.0';
const PORT = Number(process.env.FOG_PORT || 3001);
const MQTT_URL = process.env.MQTT_URL || 'mqtt://10.90.123.200:1883';

const TOPICS = {
  place1: 'smartparking/P06/place1/etat',
  place2: 'smartparking/P06/place2/etat',
  barrierState: 'smartparking/barriere/etat',
  barrierCommand: 'smartparking/barriere/commande',
};

const state = {
  places: { place1: null, place2: null },
  barrier: null,
  updatedAt: null,
};

const server = http.createServer((request, response) => {
  if (request.url === '/health' && request.method === 'GET') {
    response.writeHead(200, { 'content-type': 'application/json' });
    response.end(JSON.stringify({ ok: true, mqttConnected: mqttClient.connected }));
    return;
  }

  response.writeHead(404, { 'content-type': 'text/plain' });
  response.end('Not found. WebSocket endpoint: /ws');
});

const webSocketServer = new WebSocketServer({ server, path: '/ws' });
const mqttClient = mqtt.connect(MQTT_URL, {
  clientId: `smartparking-fog-${process.pid}`,
  clean: true,
  reconnectPeriod: 2000,
  connectTimeout: 10_000,
});

function snapshot() {
  const knownPlaces = Object.values(state.places).filter((value) => value !== null);
  const allPlacesKnown = knownPlaces.length === 2;
  const freeCount = allPlacesKnown
    ? Object.values(state.places).filter((value) => value === 'LIBRE').length
    : null;

  return {
    ...state,
    freeCount,
    complete: allPlacesKnown ? freeCount === 0 : null,
  };
}

function broadcast(message) {
  const encoded = JSON.stringify(message);
  for (const client of webSocketServer.clients) {
    if (client.readyState === WebSocket.OPEN) client.send(encoded);
  }
}

function publishState() {
  state.updatedAt = new Date().toISOString();
  broadcast({ type: 'state', data: snapshot() });
}

webSocketServer.on('connection', (socket) => {
  console.log('Client WebSocket connecté');
  socket.send(JSON.stringify({ type: 'state', data: snapshot() }));

  socket.on('message', (raw) => {
    let message;
    try {
      message = JSON.parse(raw.toString());
    } catch {
      socket.send(JSON.stringify({ type: 'error', message: 'JSON invalide' }));
      return;
    }

    const command = typeof message.command === 'string'
      ? message.command.trim().toUpperCase()
      : '';

    if (message.type !== 'command' || !['OUVRIR', 'FERMER'].includes(command)) {
      socket.send(JSON.stringify({
        type: 'error',
        message: 'Commande attendue: {"type":"command","command":"OUVRIR"|"FERMER"}',
      }));
      return;
    }

    if (!mqttClient.connected) {
      socket.send(JSON.stringify({ type: 'error', message: 'Broker MQTT indisponible' }));
      return;
    }

    mqttClient.publish(TOPICS.barrierCommand, command, { qos: 1, retain: false }, (error) => {
      if (error) {
        socket.send(JSON.stringify({ type: 'error', message: 'Échec de publication MQTT' }));
        console.error('Erreur de publication MQTT:', error.message);
        return;
      }
      console.log(`Commande publiée: ${TOPICS.barrierCommand} ${command}`);
      socket.send(JSON.stringify({ type: 'command_sent', command }));
    });
  });
});

mqttClient.on('connect', () => {
  console.log(`Connecté au broker MQTT ${MQTT_URL}`);
  mqttClient.subscribe('smartparking/#', { qos: 1 }, (error) => {
    if (error) console.error('Échec abonnement MQTT:', error.message);
    else console.log('Abonné à smartparking/#');
  });
});

mqttClient.on('reconnect', () => console.log('Reconnexion au broker MQTT…'));
mqttClient.on('error', (error) => console.error('Erreur MQTT:', error.message));

mqttClient.on('message', (topic, payload) => {
  const value = payload.toString().trim().toUpperCase();

  if (topic === TOPICS.place1 && ['LIBRE', 'OCCUPEE'].includes(value)) {
    state.places.place1 = value;
  } else if (topic === TOPICS.place2 && ['LIBRE', 'OCCUPEE'].includes(value)) {
    state.places.place2 = value;
  } else if (topic === TOPICS.barrierState && ['OUVERT', 'FERME'].includes(value)) {
    state.barrier = value;
  } else {
    return;
  }

  console.log(`MQTT ${topic}: ${value}`);
  publishState();
});

server.listen(PORT, HOST, () => {
  console.log(`Passerelle Fog en écoute sur http://${HOST}:${PORT}`);
  console.log(`WebSocket: ws://<IP_DU_PC>:${PORT}/ws`);
  console.log(`Santé: http://<IP_DU_PC>:${PORT}/health`);
});

function shutdown() {
  console.log('\nArrêt de la passerelle…');
  webSocketServer.close();
  mqttClient.end(false, {}, () => server.close(() => process.exit(0)));
}

process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
