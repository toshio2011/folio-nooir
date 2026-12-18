# Enrollment implementation checkpoint — 2026-12-18

Source: PR #91 head d489b4a9beeadd85c424c9c5d2e518fadb9112bc. Companion to ROADMAP-ALIGNMENT-2026-12-18.md.

Verified source findings:
- src/util/ResourceCatalogEnrollment.h and .cpp: provisionedResourceProvider(bool isX3), Provider constructor maps only x3/x4; native-font acquire returns nullptr. Existing stable endpoint points to resources-production; signature, sequence floor, source/keyset and HTTPS checks already present.
- src/main.cpp:472 passes gpio.deviceIsX3(). HalGPIO.h exposes only X3/X4 runtime enum; do not infer S3/Picco identity from that boolean.
- src/util/NooirDeviceProfile.h already defines Model::{X3, OriginalX4, X4Pro, X4Classic, BooxPicco} and nativeFonts/PSRAM capabilities. Reuse it, no parallel device model.
- lib/ResourceTransfer/AuthenticatedResourceInstall.h provides shared context, bound installer dispatcher, cancellation and durable publication interfaces. Native font activation is not implemented by the current C3 path.

Next implementation: locate existing compile-time/runtime model selection, map explicit Model to exact catalog ID and bit with fail-closed unknown identity, preserve C3 behavior and disabled defaults, test all five identities. Then reconcile per-category installers and native font routes with PR #71 and S3/Picco owners; compare pinned CrossInk implementation. Do not broaden signed compatibility before evidence. No firmware patch, compilation, CI, publication or signature changes performed at this checkpoint.
