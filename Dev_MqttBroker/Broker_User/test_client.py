import asyncio
from amqtt.client import MQTTClient
from amqtt.mqtt.constants import QOS_1

# Đưa username/password trực tiếp vào URL
BROKER_URL = "mqtt://BinhRuouMo:03102004@192.168.1.109:1883"

async def test_client():
    client = MQTTClient()
    try:
        await client.connect(BROKER_URL)
        print("Connected to broker")

        # Subscribe vào topic
        await client.subscribe([("Broker/Esp32", QOS_1)])
        print("Subscribed to Broker/Esp32")

        # Publish 1 message
        await client.publish("Broker/Esp32", b"Hello MQTT!", qos=QOS_1)
        print("Published message to Broker/Esp32")

        # Đợi nhận message trong 5 giây
        try:
            message = await asyncio.wait_for(client.deliver_message(), timeout=5)
            if message:
                packet = message.publish_packet
                print(f"Received: {packet.variable_header.topic_name} => {packet.payload.data.decode()}")
        except asyncio.TimeoutError:
            print("No message received (timeout)")

        await client.disconnect()
    except Exception as e:
        print(f"Connection failed: {e}")

if __name__ == "__main__":
    asyncio.run(test_client())
