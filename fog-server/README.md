# Passerelle Fog Smart Parking

Cette passerelle relie Mosquitto à l'application via WebSocket. Elle relaie les états MQTT aux clients connectés et reçoit leurs commandes de barrière.

## Installation et démarrage (Windows PowerShell)

Depuis ce dossier (`fog-server`) :

```powershell
npm.cmd install
npm.cmd start
```

Par défaut, le serveur MQTT est `mqtt://10.90.123.200:1883`, et le serveur WebSocket écoute sur le port `3001` sur toutes les interfaces réseau. Pour utiliser une autre adresse broker :

```powershell
$env:MQTT_URL = "mqtt://10.90.123.200:1883"
npm.cmd start
```

Trouvez l'adresse IPv4 du PC Fog avec `ipconfig`. Le téléphone doit être sur le même réseau et l'application doit se connecter à :

```text
ws://<IPv4_DU_PC_FOG>:3001/ws
```

Autorisez les connexions entrantes TCP sur le port `3001` dans le pare-feu Windows, si celui-ci les bloque. Le broker doit aussi écouter sur une interface accessible du réseau, et pas uniquement sur `localhost`.

Test HTTP facultatif de disponibilité : ouvrez `http://<IPv4_DU_PC_FOG>:3001/health`. Le résultat indique `mqttConnected`.

## Format WebSocket

À la connexion, le client reçoit une trame d'état initiale. Une trame est ensuite envoyée à chaque changement reconnu :

```json
{
  "type": "state",
  "data": {
    "places": { "place1": "LIBRE", "place2": "OCCUPEE" },
    "barrier": "FERME",
    "updatedAt": "2026-12-13T12:00:00.000Z",
    "freeCount": 1,
    "complete": false
  }
}
```

Les états inconnus sont `null`; `freeCount` et `complete` restent `null` tant que les deux places n'ont pas été reçues. Depuis l'application, envoyer l'un des messages suivants :

```json
{"type":"command","command":"OUVRIR"}
{"type":"command","command":"FERMER"}
```

La passerelle publie ces commandes sur `smartparking/barriere/commande` avec QoS 1. PC2 actionne le servo et publie ensuite `OUVERT` ou `FERME` sur `smartparking/barriere/etat`, qui est retransmis aux clients WebSocket.

## Vérification MQTT

Dans un autre terminal PowerShell, écoutez les états :

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 10.90.123.200 -p 1883 -t "smartparking/#" -v
```

Au démarrage, les logs Fog doivent indiquer la connexion au broker et l'abonnement `smartparking/#`. Les publications PC1 doivent être visibles dans les logs Fog et dans le terminal `mosquitto_sub`.

Pour vérifier le trajet commande, une fois qu'un client WebSocket envoie `OUVRIR`, `mosquitto_sub` doit afficher :

```text
smartparking/barriere/commande OUVRIR
```

PC2 doit ensuite publier `smartparking/barriere/etat OUVERT`. Le log Fog confirme la réception et la passerelle émet alors une nouvelle trame `state` aux clients WebSocket.

La commande existante `mosquitto_pub` permet aussi de vérifier le chemin retour broker → Fog → WebSocket en publiant un état de test :

```powershell
& "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 10.90.123.200 -p 1883 -t "smartparking/P06/place1/etat" -m "OCCUPEE" -q 1 -r
```

Ne lancez pas ce test simultanément avec PC1 sur le même topic, sinon le test et le capteur se remplaceront mutuellement.
