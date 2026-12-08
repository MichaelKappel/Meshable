# Architecture and engineering decisions

## Scope
Prefer a small modular monolith over frameworks and speculative services. C++17 core owns message validation, outbound queueing and a separate incoming FIFO; protocol adapters own native addressing, packet formats and crypto; hardware drivers own physical radio and peripherals. A future radio manager must arbitrate all physical access. Board-specific wiring remains in board support packages. No OS-specific headers in the core. The current cooperative service has two protocol slots for the initial scope; extend adapter registration only when a third protocol is required. Current queue limits (16 messages, 160 text bytes, 80 address bytes) are provisional simulator bounds, not verified protocol limits. Protocol-specific validation must precede RF submission.

Python portal: thin WSGI routes -> catalog service -> repository interface. A static read-only repository suffices until release publishing or admin writes are implemented. MySQL remains the production database choice; add a connector, migrations, credentials and integration tests when required. No frontend build or framework. Installer uses plain JavaScript for passive capability detection, a same-origin read-only release catalog check with retry, and a local checklist; explicit static allowlist and dedicated recovery/release content. Optional local file SHA-256 tool uses Web Crypto with a 16 MiB bound, no upload or persistence, and ignores superseded async reads. No USB access. `/api/v1/status` reports the deployed portal version, not firmware compatibility. Keep app files outside public document root; use hosting-managed WSGI.

## Invariants
- Only one protocol owns the simulated radio lease at a time; switching requires confirmed release. Failed stop or failed start cleanup enters release-pending state; no new starts/submissions until explicit successful shutdown. See [radio lifecycle contract](long-term-memory/architecture/radio-lifecycle.md#contract-and-failure-paths).
- Adapter submit means accepted, not delivered. Failed submissions are reported and removed from the queue; no retry/persistence yet.
- Queued messages can be cancelled by ID before submission; queue counts are exposed per network. Core is single-owner/cooperative, not thread-safe. No unbounded queue or implicit bridging.
- Never publish a binary or enable installation before board compatibility, actual protocol interoperability and recovery are validated.
- Test every new behavior; use explicit errors and simple composition; add dependencies only when needed.

## Next milestone
The [stage-gated hardware roadmap](long-term-memory/architecture/pager-roadmap.md#stage-gates) owns the current delivery sequence. Real compile-only evidence comes first; the existing diagnostic lacks charger initialization and is not approved to boot on hardware. Before physical testing implement and validate safe PMIC initialization, board revision and recovery per [hardware safety](long-term-memory/research/pager-evidence-review.md#hardware-safety). Then implement board controls, power, real protocols and unified messaging; only approved firmware may reach browser flashing. MySQL is deferred until justified.

No external publishing or production deployments are assumed or performed.

The incoming FIFO accepts already-decoded messages, retains their network and sender, rejects malformed or full entries and never overwrites unread messages. No authentication, deduplication or physical adapter receive path yet. 0.1.17 services one active adapter step, validates decoded output, and isolates presentation failures.

## Flagship-first design

[Owner-directed product strategy](long-term-memory/decisions/flagship-capabilities.md#product-principle): preserve the complete Pager hardware experience, use board-specific features where needed, and keep reusable services separate from device and protocol boundaries. A future device may expose fewer capabilities; it does not set a ceiling for the Pager.

## Integrated application boundary

The [flagship app integration](long-term-memory/architecture/pager-integration.md#implemented-host-contract) supplies a device-local shell, logical input controller, explicit review/confirm, and network-independent power view. The terminal simulator shares this code; the SDK-facing power transport remains unattached in the diagnostic. Physical display/keyboard, protocol, board bootstrap and storage remain unimplemented.

## Integrated I/O

[Current I/O contract](long-term-memory/architecture/pager-io-integration.md#implemented-host-contract) adds strip-based color rendering, PCM alerts, input quarantine and adapter-driven RX/timer service, all host tested. No hardware binding or safe boot established.
