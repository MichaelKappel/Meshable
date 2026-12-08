"use strict";
// Local-only SHA-256 utility. No upload, firmware parsing, or serial operations.
(() => {
  const file = document.getElementById("firmware-file");
  const expected = document.getElementById("expected-sha256");
  const digest = document.getElementById("computed-sha256");
  const status = document.getElementById("file-status");
  const limit = 16 * 1024 * 1024;
  let revision = 0;
  function compare() {
    const hash = digest.textContent;
    if (!/^[a-f0-9]{64}$/.test(hash)) return;
    const value = expected.value.trim().toLowerCase();
    status.textContent = !value ? "SHA-256 calculated. No reference checksum supplied."
      : !/^[a-f0-9]{64}$/.test(value) ? "Enter a 64-character hexadecimal reference checksum."
      : value === hash ? "Checksum matches. This does not establish authenticity or compatibility."
      : "Checksum mismatch. Do not use this file.";
  }
  async function calculate() {
    const current = ++revision;
    digest.textContent = "—";
    const selected = file.files[0];
    if (!selected) { status.textContent = "No file selected."; return; }
    if (!window.isSecureContext || !globalThis.crypto?.subtle) {
      status.textContent = "SHA-256 requires a secure browser context with Web Crypto."; return;
    }
    if (selected.size === 0 || selected.size > limit) {
      status.textContent = "Select a nonempty file no larger than 16 MiB."; return;
    }
    status.textContent = "Calculating locally…";
    try {
      const bytes = await selected.arrayBuffer();
      if (current !== revision) return;
      if (bytes.byteLength !== selected.size) throw new Error("File size changed");
      const result = await crypto.subtle.digest("SHA-256", bytes);
      if (current !== revision) return;
      digest.textContent = Array.from(new Uint8Array(result), b => b.toString(16).padStart(2, "0")).join("");
      compare();
    } catch (_) {
      if (current === revision) status.textContent = "Unable to read or hash this file. Select it again.";
    }
  }
  file.addEventListener("change", calculate);
  expected.addEventListener("input", compare);
})();
