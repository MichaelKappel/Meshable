# Release lookup and private build output

## Implementation
Source 0.1.8 derives from 0.1.7 archive; no Git metadata. No additional production dependencies. [Installer JS](../../../backend/app/static/installer.js) reads the existing same-origin release endpoint on LR1121 selection and explicit refresh. It distinguishes confirmed empty from HTTP/network/invalid state and aborts obsolete requests. Timeout is eight seconds; browser uses AbortController. No release schema for published firmware yet; unexpected nonempty or unlocked API state fails closed. No file picker on normal install, no serial access or firmware download. Existing lock remains.

[Compile wrapper](../../../tools/compile_probe.py) now optionally retains application-only bytes outside the repository via `--application` with `--receipt`; distinct new paths, no overwrite, source and binary hashes, not a signed or complete flash image. Default temporary discard unchanged. If either output fails to write, treat the pair as incomplete and use new paths on retry. Diagnostic source 0.1.6 and portable C++ core unchanged. No binary included in distributions.

## Validation
18 portal unittest cases, 15 tool unittest cases, 3 Release CTest suites and 2 Node scripts passed; simulator executed. Node installer checks mock the API and DOM; not physical browser evidence. Arduino CLI and PlatformIO absent; compile probe exits blocked (2). No actual firmware compile, browser smoke rerun, hardware, live deployment, redirect, publication or MySQL proof. Intake contains only empty placeholders. Protected anchors preserved. Human review pending.

Back: [pointer ledger](../../../.uai/long-term-memory.uai), [durable index](../index.md).
