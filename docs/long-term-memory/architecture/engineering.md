# Engineering best practices
## Review checklist
- Keep hardware-independent logic in core, pins in board support, protocol semantics in adapters. Prefer simple composition, explicit ownership and errors; avoid framework-driven architecture.
- Use bounded buffers, no silent failures, no busy loops; preserve adapter lifecycle and distinguish queued/submitted/delivered. Test invalid bytes, overflow, failure, switching and recovery.
- Use Python standard library until a concrete dependency is justified; app factory owns composition and catalog repository owns device data. Add tests for every route/validation change, escape HTML, deny unexpected methods and file paths. No user data or telemetry by default.
- Keep credentials outside code, ZIP and docroot; redact server logs. Never enable serial, flash or write routes without security and recovery review.
- Test on native before embedded, inspect compiler warnings, use small reversible changes; record limitations. Avoid unnecessary dependencies, duplication, generated files and speculative abstraction.
- Package from allowlisted files, keep memory in private source ZIP only, verify checksums and restore prior approved packages. No live deployment or publication without owner authority.
- Review source evidence and update typed memory and durable pointers after accepted changes; run handoff checks. Human reviews proposed decisions. Back to [ledger](../../../.uai/long-term-memory.uai).

- Review flagship coverage against the [capability inventory](../decisions/flagship-capabilities.md#capability-inventory). Reject reductions made solely for portability; capability-specific board modules are legitimate.
