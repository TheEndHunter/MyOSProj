# Storage, DMA and VFS

14 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | F01 |
| [F03 — FAT12/16/32 read validation](tasks/F03-fat12-16-32-read-validation.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F04 — exFAT read validation and hardening](tasks/F04-exfat-read-validation-and-hardening.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F05 — Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F01, S04 |
| [F06 — Ext4 extent and feature coverage](tasks/F06-ext4-extent-and-feature-coverage.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | F05 |
| [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | F03, F04, F05 |
| [F07 — Ext4 indexed directories and metadata checksums](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | F06 |
| [F13 — Writable filesystem and storage policy](tasks/F13-writable-filesystem-and-storage-policy.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | F09, F11 |
| [F08 — Ext journal recovery design and read-only replay](tasks/F08-ext-journal-recovery-design-and-read-only-replay.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | F07 |
| [F14 — First FAT32 write transaction and flush path](tasks/F14-first-fat32-write-transaction-and-flush-path.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | F13, F03, F11 |
| [F10 — Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | F09, O02, O05, U05 |
| [F12 — DMA scatter/gather and IOMMU groundwork](tasks/F12-dma-scatter-gather-and-iommu-groundwork.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | F11, P04, D14, I08 |
