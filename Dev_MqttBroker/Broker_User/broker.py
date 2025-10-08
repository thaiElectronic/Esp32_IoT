import asyncio
from amqtt.broker import Broker

config = {
    "listeners": {
        "default": {
            "type": "tcp",
            "bind": "0.0.0.0:1883"   # Lắng nghe mọi IP, port 1883
        }
    },
    "sys_interval": 10,
    "auth": {
        "allow-anonymous": False,
        "password-file": "passwd.txt"
    }
}

async def start_broker():
    broker = Broker(config)
    await broker.start()
    print("MQTT Broker is running on port 1883...")
    # giữ cho broker chạy mãi
    await asyncio.Event().wait()

if __name__ == "__main__":
    asyncio.run(start_broker())
