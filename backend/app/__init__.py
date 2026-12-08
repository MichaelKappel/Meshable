from app.application.catalog import CatalogService
from app.infrastructure.catalog import StaticDeviceRepository
from app.interfaces.http import Portal


def create_app() -> Portal:
    return Portal(CatalogService(StaticDeviceRepository()))
