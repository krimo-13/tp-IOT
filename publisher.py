"""Publie des télémétries simulées vers Mosquitto toutes les 3 secondes."""

import json
import random
import time
from datetime import datetime, timezone

import paho.mqtt.client as mqtt

BROKER_HOST = "localhost"
BROKER_PORT = 1883
TOPIC_PREFIX = "tp-iot"
PUBLISH_INTERVAL_SECONDS = 3
LABS = ("lab1", "lab2", "lab3")


def make_telemetry(sensor: str) -> dict:
    if sensor == "temperature":
        value, unit = round(random.uniform(18.0, 32.0), 1), "C"
    elif sensor == "humidite":
        value, unit = round(random.uniform(35.0, 80.0), 1), "%"
    elif sensor == "pression":
        value, unit = round(random.uniform(990.0, 1035.0), 1), "hPa"
    elif sensor == "mouvement":
        value, unit = random.choice((0, 0, 0, 1)), "0/1"
    else:
        raise ValueError(f"Capteur inconnu : {sensor}")
    return {"sensor": sensor, "value": value, "unit": unit, "timestamp": datetime.now(timezone.utc).isoformat()}


def main() -> None:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="tp-iot-publisher")
    client.connect(BROKER_HOST, BROKER_PORT, keepalive=60)
    client.loop_start()
    print(f"Publisher connecté à mqtt://{BROKER_HOST}:{BROKER_PORT}")
    print("Publication toutes les 3 secondes. Arrêt avec Ctrl+C.\n")
    try:
        while True:
            for lab in LABS:
                for sensor in ("temperature", "humidite", "pression", "mouvement"):
                    telemetry = {"lab": lab, **make_telemetry(sensor)}
                    topic = f"{TOPIC_PREFIX}/{lab}/telemetry/{sensor}"
                    result = client.publish(topic, json.dumps(telemetry), qos=0, retain=True)
                    result.wait_for_publish()
                    print(f"Publié sur {topic} : {telemetry}")
            time.sleep(PUBLISH_INTERVAL_SECONDS)
    except KeyboardInterrupt:
        print("\nArrêt du publisher.")
    finally:
        client.loop_stop()
        client.disconnect()


if __name__ == "__main__":
    main()
