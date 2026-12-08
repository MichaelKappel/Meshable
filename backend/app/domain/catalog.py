from dataclasses import dataclass

@dataclass(frozen=True, slots=True)
class Device:
    id: str
    manufacturer: str
    name: str
    platform: str
    radio: str
    status: str
