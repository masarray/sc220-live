# P23 — Session persistence and startup restoration candidate

Baseline: d4d83d885600bbf0769e5b42481dad05859f34a6. The P22 Windows job is preserved on its canonical branch until completion.

Root causes: Signature setters ran before the first-party VST3 parameter facade was bound; six insert slots were reconstructed as defaults on every launch. A single combined bypass bit also lost independent Voice/Music state.

Implementation: move Signature scalar restore to the pre-callback hook after bundled plugin binding; migrate separate bypass keys from the old combined key. Versioned six-position rack XML distinguishes empty from legacy missing session. Records store portable bundled IDs or selected absolute VST3 path, exact JUCE plugin UID, bypass and bounded opaque binary state. No broad scan. Missing/unavailable state retained for retry/removal; UI flags missing slots. Restore before first callback, initial bypass applied before publication. At clean exit destroy editors, save ordinary controls/routing, remove the audio callback, then capture opaque vendor state. A snapshot failure preserves previous rack. Invalid/future session backup under fxRackSessionRecovery. Keep GO LIVE disarmed on startup; no new ASIO buffers, live snapshot or periodic plugin queries.

Scope boundary: session save on orderly exit, not crash recovery or explicit preset export/import. In-process third-party plugin state calls may still hang/crash; no claim of native fault isolation. State above 8 MiB per slot is rejected; previous complete snapshot retained. Actual vendor state restoration and generated UI require native CI and physical UI qualification. Sibling VST smoke now performs a binary codec and exact UID restoration check before existing finite processing and bypass tests; it does not prove every vendor parameter or plugin state behavior.

No main merge or public stable release.

Hardening: preserve saved Signature macro values when its binary fails to bind; validate the restored candidate after refreshing preparation. Added smoke coverage for complete six-slot schema, explicit empties, arbitrary binary state, invalid base64, unknown schema version, duplicate indices, exact-UID mismatch, and initial bypass. These tests are compiled/run by native packaging smoke; results pending until exact candidate CI completes.
