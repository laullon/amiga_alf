# A.L.F. v1.0 release checklist

Use this list for the revision you intend to distribute. A passing test on an earlier build remains useful evidence, but record the candidate commit and ADF hash for the final run.

- [ ] From a clean checkout, run the [host and KS1.3 emulator checks](emulator-testing.md). Build the default runtime ADF. Keep the emulator fixture out of the starter pack.
- [ ] Complete the [physical tester checklist](first-test-guide.md#9-first-test-report) on an A500 and a Gotek. Record stock launch, disk swap, manual return, optional Load Startup, cached boot and saved favourites. The bundled game uses one disk, so include a separate multidisk test.
- [ ] Review the [game provenance](starter-games.md), corresponding sources and notices against the actual files. Confirm distribution permission for the exact bundled game images and their assets before publishing.
- [ ] Set the release identifier in the packager and the archive filename. Use the [packaging guide](starter-pack-building.md) at release time and record the ZIP hash.
- [ ] Extract the archive into a fresh directory. Check its manifest, hashes and source revision. Read its own START-HERE guide and test the USBROOT contents on a spare stick. Confirm the optional STM32F105 update is outside USBROOT and no ROMs or private library paths are present.
- [ ] Publish only after acceptance. Link the actual release and checksums from the README and retain recovery instructions for testers.
