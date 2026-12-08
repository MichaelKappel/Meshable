"""Read-only catalog for the development milestone; replace with MySQL when needed."""
from app.domain.catalog import Device


class StaticDeviceRepository:
    def list_devices(self) -> list[Device]:
        return [Device('lilygo-tlora-pager-lr1121', 'LILYGO', 'T-LoRa Pager LR1121',
                       'ESP32-S3', 'LR1121', 'development')]
