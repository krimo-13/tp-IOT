"""Backend Flask : reçoit MQTT puis diffuse les télémétries au navigateur en SSE."""

import json
from pathlib import Path
from queue import Empty, Queue
from threading import Lock

from flask import Flask, Response, send_from_directory, stream_with_context
import paho.mqtt.client as mqtt

BASE_DIR = Path(__file__).resolve().parent
BROKER_HOST = "localhost"
BROKER_PORT = 1883
MQTT_TOPIC = "tp-iot/+/telemetry/+"

app = Flask(__name__)
latest: dict[str, dict[str, dict]] = {}
clients: set[Queue] = set()
clients_lock = Lock()


def broadcast(telemetry: dict) -> None:
    with clients_lock:
        for client_queue in clients.copy():
            client_queue.put(telemetry)


def on_connect(client: mqtt.Client, userdata, flags, reason_code, properties) -> None:
    if reason_code.is_failure:
        print(f"Connexion MQTT refusée : {reason_code}")
        return
    client.subscribe(MQTT_TOPIC, qos=0)
    print(f"Backend MQTT connecté, abonné à {MQTT_TOPIC}")


def on_message(client: mqtt.Client, userdata, message: mqtt.MQTTMessage) -> None:
    try:
        telemetry = json.loads(message.payload.decode("utf-8"))
        _, lab, _, sensor = message.topic.split("/")
        if telemetry.get("lab") != lab or telemetry.get("sensor") != sensor:
            raise ValueError("Le contenu JSON ne correspond pas au topic MQTT")
        if sensor not in {"temperature", "humidite", "pression", "mouvement"}:
            raise ValueError("Capteur inconnu")
    except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as error:
        print(f"Message MQTT ignoré ({message.topic}) : {error}")
        return
    latest.setdefault(lab, {})[sensor] = telemetry
    broadcast(telemetry)
    print(f"Reçu : {lab} / {sensor} = {telemetry['value']} {telemetry['unit']}")


def start_mqtt() -> mqtt.Client:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="tp-iot-flask-backend")
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(BROKER_HOST, BROKER_PORT, keepalive=60)
    client.loop_start()
    return client


@app.get("/")
def index() -> Response:
    return send_from_directory(BASE_DIR, "index.html")


@app.get("/style.css")
def stylesheet() -> Response:
    return send_from_directory(BASE_DIR, "style.css")


@app.get("/script.js")
def javascript() -> Response:
    return send_from_directory(BASE_DIR, "script.js")


@app.get("/events")
def events() -> Response:
    def event_stream():
        client_queue: Queue = Queue()
        with clients_lock:
            clients.add(client_queue)
        try:
            for lab_data in latest.values():
                for telemetry in lab_data.values():
                    yield f"data: {json.dumps(telemetry)}\n\n"
            while True:
                try:
                    telemetry = client_queue.get(timeout=15)
                    yield f"data: {json.dumps(telemetry)}\n\n"
                except Empty:
                    yield ": keep-alive\n\n"
        finally:
            with clients_lock:
                clients.discard(client_queue)

    return Response(stream_with_context(event_stream()), mimetype="text/event-stream", headers={"Cache-Control": "no-cache", "X-Accel-Buffering": "no"})


if __name__ == "__main__":
    start_mqtt()
    app.run(host="127.0.0.1", port=5000, debug=False, threaded=True)
