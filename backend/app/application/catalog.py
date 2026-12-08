from typing import Protocol
from app.domain.catalog import Device

class DeviceRepository(Protocol):
    def list_devices(self) -> list[Device]: ...

class CatalogService:
    def __init__(self, repository: DeviceRepository) -> None:
        self._repository = repository

    def devices(self) -> list[Device]:
        return self._repository.list_devices()
