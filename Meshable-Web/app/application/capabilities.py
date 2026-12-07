"""Public, curated capability evidence; never an installation authorization."""
from dataclasses import dataclass


@dataclass(frozen=True)
class Capability:
    id: str
    title: str
    maturity: str
    evidence: str
    next_step: str
    guide: str
    contribution: str


# Maturity describes the available evidence, not percent completion or priority.
CAPABILITIES = (
    Capability('messaging', 'Messaging and inbox', 'host-tested',
               'Bounded queues, exact reviewed return of queued messages to RAM drafts, local unread state, reviewed read-match cleanup and single removal and RAM draft pause/resume in the host simulator; no RF delivery.',
               'Integrate real adapters and validate on target.', '/docs/messaging', 'Exercise manual scenarios and report reproducible host bugs.'),
    Capability('controls', 'Display, input and alerts', 'host-tested',
               'Logical display, four-scanline bounded pixel updates with shared-bus deferral, detached ST7796-family transport SDK-double tested, reusable frame buffer, input, countdown, Saver and screen-off service; no physical timing or sound proof.',
               'Verify target panel geometry, command/CS/DC and polling latency; bind and measure physical display, keyboard, audio and wake.', '/docs/controls', 'Review accessible workflows and host interaction regressions.'),
    Capability('storage', 'Storage and backups', 'host-tested',
               'SD-surrogate journals and archives use synthetic data; detached native FAT ownership is SDK-double tested.',
               'Validate target FatFs ABI, electrical ownership and authenticated persistence.', '/docs/storage', 'Review journal tests and recovery documentation using synthetic data.'),
    Capability('native-build', 'Native build (G0)', 'blocked',
               'Pinned ESP-IDF build procedure, manual-only public compile workflow, selected-source integration review and build readiness workshop, host stack comparisons, receipt-bound stack report checks and host doubles; no genuine target build receipt or hosted run.',
               'Run two clean device-free ESP-IDF 5.5.6 builds, verify stack report inventory and compare receipts.', '/build-readiness', 'Contribute a reproducible compile-only build and reviewed allowlisted evidence.'),
    Capability('board', 'Board bootstrap (G1)', 'unvalidated',
               'Pager LR1121 is the flagship development target; physical boot and recovery have not been validated.',
               'Review power rails, charger, pin/IRQ ownership and recovery before any authorized boot.', '/devices', 'Identify board variants and review hardware documentation; do not flash.'),
    Capability('radio', 'Native mesh interoperability', 'unvalidated',
               'Public protocol fixture checks only; no physical RF, bridge or simultaneous single-radio reception.',
               'Integrate and validate native MeshCore and Meshtastic under applicable regional rules.', '/docs/messaging', 'Review protocol and driver boundaries without real transmissions.'),
    Capability('security', 'Production identity and private storage', 'unvalidated',
               'Host public-fixture cryptography and synthetic vault tests are not production trust.',
               'Vet provider, entropy, key custody and authenticated storage.', '/docs/storage', 'Review security design without posting secrets or exploit details.'),
    Capability('portal', 'Website and local verification', 'host-tested',
               'Read-only WSGI preview, recorded simulator tour and lessons, self-contained offline field guide, linked manual topics, exact package fingerprint, local file/plan and deployment checks; deployment and browser validation separate.',
               'Compare served version and fingerprint with the website ZIP; check live accessibility and manual examples.', '/deployment', 'Report version mismatches, broken instructions, keyboard or browser issues.'),
    Capability('release', 'Firmware installation', 'locked',
               'No approved public firmware or compatible release artifact.',
               'Require G0/G1, physical and recovery evidence and explicit release approval.', '/install', 'Review safety and recovery documentation; do not bypass the installer.'),
)

MATURITY_LABELS = {'host-tested': 'Host tested', 'blocked': 'Blocked',
                   'unvalidated': 'Not physically / production validated', 'locked': 'Locked'}
