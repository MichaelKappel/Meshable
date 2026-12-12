import unittest
import source_test_bootstrap  # production entry, once per test interpreter
from app.application.catalog import CatalogService
from app.infrastructure.catalog import StaticDeviceRepository


class CatalogTests(unittest.TestCase):
    def test_first_device(self):
        devices = CatalogService(StaticDeviceRepository()).devices()
        self.assertEqual(len(devices), 1)
        self.assertEqual(devices[0].id, 'lilygo-tlora-pager-lr1121')
        self.assertEqual(devices[0].status, 'development')
        self.assertEqual(devices[0].radio, 'LR1121')
