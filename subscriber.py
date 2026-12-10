"""Affiche dans le terminal les télémétries MQTT reçues."""

import json

import paho.mqtt.client as mqtt

BROKER_HOST = "localhost"
BROKER_PORT = 1883
TOPIC = "tp-iot/telemetry/#"


def on_connect(client: mqtt.Client, userdata, flags, reason_code, properties) -> None:
    if reason_code.is_failure:
        print(f"Connexion MQTT refusée : {reason_code}")
        return
    client.subscribe(TOPIC, qos=0)
    print(f"Subscriber connecté à mqtt://{BROKER_HOST}:{BROKER_PORT}")
    print(f"Abonné à {TOPIC}. En attente de messages...\n")


def on_message(client: mqtt.Client, userdata, message: mqtt.MQTTMessage) -> None:
    try:
        telemetry = json.loads(message.payload.decode("utf-8"))
        print(
            f"[{telemetry['timestamp']}] "
            f"{telemetry['sensor']} = {telemetry['value']} {telemetry['unit']} "
            f"(topic : {message.topic})"
        )
    except (UnicodeDecodeError, json.JSONDecodeError, KeyError) as error:
        print(f"Message invalide sur {message.topic} : {error}")


def main() -> None:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="tp-iot-subscriber")
    client.on_connect = on_connect
    client.on_message = on_message

    try:
        client.connect(BROKER_HOST, BROKER_PORT, keepalive=60)
        client.loop_forever()
    except KeyboardInterrupt:
        print("\nArrêt du subscriber.")
    finally:
        client.disconnect()


if __name__ == "__main__":
    main()
