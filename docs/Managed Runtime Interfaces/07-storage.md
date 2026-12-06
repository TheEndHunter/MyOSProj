# Storage, VFS and DMA

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| F01 | [Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md) | B02 | 3 |
| F02 | [Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md) | F01 | 4 |
| F03 | [FAT12/16/32 read validation](tasks/F03-fat12-16-32-read-validation.md) | F02 | 5 |
| F04 | [exFAT read validation and hardening](tasks/F04-exfat-read-validation-and-hardening.md) | F02 | 5 |
| F05 | [Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md) | F02 | 5 |
| F06 | [Ext4 extent and feature coverage](tasks/F06-ext4-extent-and-feature-coverage.md) | F05 | 6 |
| F07 | [Ext4 indexed directories and metadata checksums](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md) | F06 | 7 |
| F08 | [Ext journal recovery design and read-only replay](tasks/F08-ext-journal-recovery-design-and-read-only-replay.md) | F07 | 8 |
| F09 | [VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md) | F03, F04, F05 | 6 |
| F10 | [Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md) | F09, O02, O05, U05 | 11 |
| F11 | [DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md) | F01, S04 | 5 |
| F12 | [DMA scatter/gather and IOMMU groundwork](tasks/F12-dma-scatter-gather-and-iommu-groundwork.md) | F11, P04 | 9 |
| F13 | [Writable filesystem and storage policy](tasks/F13-writable-filesystem-and-storage-policy.md) | F09, F11 | 7 |

## Implementation checklist

- [ ] [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md)
- [ ] [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md)
- [ ] [F03 — FAT12/16/32 read validation](tasks/F03-fat12-16-32-read-validation.md)
- [ ] [F04 — exFAT read validation and hardening](tasks/F04-exfat-read-validation-and-hardening.md)
- [ ] [F05 — Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md)
- [ ] [F06 — Ext4 extent and feature coverage](tasks/F06-ext4-extent-and-feature-coverage.md)
- [ ] [F07 — Ext4 indexed directories and metadata checksums](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md)
- [ ] [F08 — Ext journal recovery design and read-only replay](tasks/F08-ext-journal-recovery-design-and-read-only-replay.md)
- [ ] [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md)
- [ ] [F10 — Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md)
- [ ] [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md)
- [ ] [F12 — DMA scatter/gather and IOMMU groundwork](tasks/F12-dma-scatter-gather-and-iommu-groundwork.md)
- [ ] [F13 — Writable filesystem and storage policy](tasks/F13-writable-filesystem-and-storage-policy.md)
