# Portable event and service catalogue — proposed v1

This document is a design input, not a published ABI. T01 owns numeric allocation of portable enum values and versioned structures. Preserve existing hardware reservations (x64 exceptions 0–31, timer 0x30, syscall 0x80, spurious 0xFF). Never equate logical IDs to hardware vectors. Unsupported CPU features and services must return an explicit status. Only publish implemented IDs as available.

## Exceptions (prefix EX_)

| Class | Identifiers | Default owner |
|---|---|---|
| Arithmetic | DIVIDE_ERROR, INTEGER_OVERFLOW, BOUND_RANGE, FLOATING_POINT, SIMD_FAULT | core classifier, R1 policy |
| Instruction | INVALID_INSTRUCTION, PRIVILEGED_INSTRUCTION, PROCESSOR_EXTENSION | core/R0 |
| Debug | BREAKPOINT, SINGLE_STEP, DEBUG, WATCHPOINT | core + R1 mediated |
| Memory | PAGE_FAULT, MEMORY_PROTECTION, MEMORY_ACCESS, EXECUTION_VIOLATION, ALIGNMENT, ADDRESS_SIZE | core/R0 |
| CPU state | STACK_FAULT, SEGMENT_FAULT, GENERAL_PROTECTION, CONTROL_PROTECTION, MEMORY_TAG | core/R0 |
| Platform | SECURITY, VIRTUALIZATION, MACHINE_CHECK, DOUBLE_FAULT, SYSTEM_ERROR, UNKNOWN | core/R0; emergency core only |

Retain raw vector/cause, syndrome/error code, access kind, valid fault address, origin and CPU. On x64 classify #PF from error bits and CR2; #GP is ambiguous and must not always be mapped to privileged instruction. x86 vectors: 0 #DE, 1 #DB, 3 #BP, 4 #OF, 5 #BR, 6 #UD, 7 #NM, 8 #DF, 10 #TS, 11 #NP, 12 #SS, 13 #GP, 14 #PF, 16 #MF, 17 #AC, 18 #MC, 19 #XM, 20 #VE, 21 #CP, 28 #HV, 29 #VC, 30 #SX (feature/vendor dependent); 2 is NMI not synchronous fault. ARM64: ESR/EC and FAR validity, synchronous aborts/debug/SVC, IRQ/FIQ and SError distinct. RISC-V: scause interrupt bit and exception cause, stval validity; common synchronous causes 0/1 instruction misalign/access, 2 illegal, 3 breakpoint, 4/5 load misalign/access, 6/7 store/AMO misalign/access, 8/9 environment call U/S, 12/13/15 instruction/load/store page faults. Check architecture manuals when implementing optional causes. A user exception is not necessarily a recoverable language exception.

## IRQ source classes (prefix IRQ_)

- System: SYSTEM_TIMER, SCHEDULER_TIMER, LOCAL_TIMER, REALTIME_CLOCK, WATCHDOG, NMI, HARDWARE_ERROR, THERMAL, POWER, PERFORMANCE_MONITOR, IOMMU_FAULT, SPURIOUS, FIRMWARE.
- Device: STORAGE, NETWORK, USB, GRAPHICS, AUDIO, KEYBOARD, POINTER, SERIAL, DMA, GPIO, I2C, SPI, BLUETOOTH, SENSOR, HOTPLUG, ACCELERATOR, VIRTUAL_DEVICE, GENERIC_DEVICE.
- Controller providers: legacy PIC, xAPIC/x2APIC, IOAPIC, PCI MSI/MSI-X, ARM GIC/ITS, RISC-V PLIC or AIA/APLIC/IMSIC, interrupt remapping, virtual controller. Implement one verified backend at a time.

Core allocates individual source handles and routing; classes are descriptive, not a one-to-one vector mapping. Device-assigned handlers may be native trusted R0/R1 or deferred R2. Acknowledge controller correctly for actual source; no EOI on pure exception or software trap. For a level IRQ, device must be quiesced or source masked before controller completion as appropriate to controller.

## IPIs (prefix IPI_)

RESCHEDULE, TLB_INVALIDATE, STOP, PANIC, RENDEZVOUS, WAKE, WORK_AVAILABLE, THREAD_MIGRATION, CACHE_MAINTENANCE, INSTRUCTION_SYNC, DEBUG_STOP, DEBUG_RESUME, CPU_OFFLINE, CPU_CONFIGURATION, MODULE_REQUEST. Core owns all transport, critical handlers permanent; optional module requests mediated and authorized. Not all require distinct physical vectors.

## Software deferred events (prefix SWI_)

RESCHEDULE, DEFERRED_WORK, TIMER_EXPIRED, IO_COMPLETION, NETWORK_RX, NETWORK_TX, STORAGE_COMPLETION, IPC_DELIVERY, SIGNAL_DELIVERY, OBJECT_EVENT, MODULE_WORK, SECURITY_EVENT. Implement as pending bits/queues/worker threads, not necessarily a software interrupt instruction. No raw callback execution from R2.

## System lifecycle events (prefix EVENT_)

| Subject | Changes |
|---|---|
| Process | CREATED, STARTED, SUSPENDED, RESUMED, EXITING, TERMINATED |
| Thread | CREATED, STARTED, BLOCKED, MIGRATED, TERMINATED |
| Object | CREATED, MODIFIED, DELETED, OWNER_CHANGED, INTEREST_REGISTERED, INTEREST_REMOVED |
| Memory | LOW_MEMORY, CRITICAL_MEMORY, MAPPING_CHANGED, PRESSURE |
| Security | CAPABILITY_GRANTED, REVOKED, EXPIRED, ACCESS_DENIED, POLICY_CHANGED |
| Driver/module | LOADED, UNLOADED, SUSPENDED, RESUMED, UPDATED, FAILED, DEPENDENCY_UNAVAILABLE |
| Device | DISCOVERED, CONNECTED, DISCONNECTED, FAILED, RECONFIGURED |
| CPU | ONLINE, OFFLINE, IDLE, TOPOLOGY_CHANGED |
| Storage/network | VOLUME_MOUNTED, UNMOUNTED, MEDIA_CHANGED, INTERFACE_CONNECTED, DISCONNECTED, CONFIG_CHANGED |
| Power/session/system | SUSPENDING, RESUMING, SHUTDOWN_REQUESTED, POWER_SOURCE_CHANGED, SESSION_CREATED, ENDED, LOCKED, UNLOCKED, STARTUP_COMPLETE, CONFIG_CHANGED |
| Runtime | REGISTERED, UNREGISTERED, OBJECT_TRANSFER_COMPLETED |

Subscription scope, access, sequence and overflow marker required. Kernel events may not be forged by module publish operations.

## Native syscall namespace

Proposed UINT32 = category bits 31:24, service bits 23:16, operation bits 15:0. Reserve zero operation and unknown/unallocated IDs. T01 must allocate explicit stable service/operation numbers; do not derive by enum order or use raw pointer as syscall ID. No Linux/Windows numbers in native namespace. Native x64 proposed RAX number/status and RDI/RSI/RDX/R10/R8/R9 args; ARM64 X8 number, X0–X5 args, X0 status; other architecture contracts require validation. Prefer fixed-width output structures for additional results. The table below reserves categories and lists logical operation names; a logical R2 operation can use ServiceInvoke/IPC rather than dedicated CPU syscall.

| Hex category | Provider | Proposed operations | Owner task |
|---|---|---|---|
| 00 | Core | SystemQueryVersion, SystemQueryFeatures, SystemQueryArchitecture, SystemQueryABI, SystemShutdown, SystemRestart | T28 / T37-PWR |
| 01 | Process | ProcessCreate/Open/Start/Exit/Terminate/Suspend/Resume/Query/Configure/Enumerate/SetAffinity/SetPriority/Wait | T28 |
| 02 | Memory | MemoryAllocate/Free/Reserve/Commit/Decommit/Map/Unmap/Protect/Query/Remap/Lock/Unlock/Advise/MapFile/Flush; SharedMemoryCreate/Open/Map/Seal/Transfer; AddressSpaceCreate/Clone/Query/Destroy; PhysicalMemoryAllocate/Free/Map/Query; CacheClean/Invalidate/SynchronizeInstructions | T29; privileged portions T32 |
| 03 | Thread | ThreadCreate/Open/Exit/Terminate/Suspend/Resume/GetContext/SetContext/GetLocalStorage/SetLocalStorage/Wait | T28 |
| 04 | Scheduler | SchedulerYield/Sleep/Query/SetPolicy/SetAffinity | T28 |
| 05 | Sync | MutexCreate/Acquire/Release; SemaphoreCreate/Wait/Release; EventCreate/Signal/Reset/Wait; WaitSingle/Multiple/Address; WakeAddress | T30 |
| 06 | Objects | ObjectCreate/Open/Close/Delete/Query/TransferOwnership/QueryOwner/SetPermissions/RegisterInterest/RemoveInterest/QueryInterests/Map/Unmap/Read/Write/NotifyStateChanged/Wait/Subscribe; ObjectTypeRegister/Query/Unregister | T31 |
| 07 | IPC | ChannelCreate/Connect/Accept/Close; MessageSend/Receive/Reply/Cancel; HandleDuplicate/Transfer/Close; CompletionQueueCreate/Wait/Submit | T29/T30 |
| 08 | Security | CapabilityRequest/Grant/Revoke/Query/Delegate/Restrict/Enumerate; IdentityQuery/Create/Authenticate; SecurityTokenCreate/Query/Restrict; AccessCheck; PermissionQuery/Set; CertificateVerify/Query; ImageVerifySignature; SecurityAuditQuery/Subscribe | T32 |
| 09 | Time | TimeQuery/Set/QueryMonotonic; TimerCreate/Start/Cancel/Delete | T28/T30 |
| 0A | Device | DeviceEnumerate/Open/Close/Query/ClaimResource/ReleaseResource/MapMMIO; PortRead/Write | T32 |
| 0B | Driver | DriverRegister/Unregister/Query/Control | T32 |
| 0C | Interrupt | InterruptRegister/Unregister/Enable/Disable/SetAffinity/SetPriority/Query/Subscribe/Wait/Complete | T32 (native core-only where required) |
| 0D | DMA | DMAAllocate/Free/Map/Unmap/BeginDeviceAccess/EndDeviceAccess/Synchronize/QueryConstraints/QueryAddress/SetConstraints; IOMMUCreateDomain/AttachDevice/Map/Unmap | T27/T32 |
| 0E | Filesystem | FileOpen/Close/Read/Write/Seek/Flush/Query/SetAttributes/Rename/Delete/Lock; DirectoryCreate/Open/Enumerate/Delete; VolumeMount/Unmount/Query/Enumerate | T33 |
| 0F | Storage | BlockRead/Write/Flush/Query | T33 |
| 10 | Networking | SocketCreate/Bind/Connect/Listen/Accept/Send/Receive/Shutdown/Close; NetworkEnumerate/Configure/Query | T37-NET |
| 11 | Graphics | GraphicsCreateContext/DestroyContext/Submit/AllocateBuffer/MapBuffer/ShareBuffer; DisplayEnumerate/Query/SetMode/Present; WindowCreate/Destroy/Configure/Subscribe | T37-GFX |
| 12 | Audio | AudioOpenStream/CloseStream/Submit/Configure | T37-AUD |
| 13 | Input | InputEnumerate/Subscribe/Read/Configure | T37-INP |
| 14 | Power | PowerQuery/Suspend/Hibernate/SetPolicy | T37-PWR |
| 15 | Hardware | CPUEnumerate/QueryFeatures/QueryTopology/SetOnline; PlatformQuery; HardwareQuery | T32 / T37-RES |
| 16 | Debug | DebugAttach/Detach/ReadMemory/SetBreakpoint | T37-DBG |
| 17 | Diagnostics | LogWrite/Read; TraceSubscribe; CrashDumpRequest | T37-DBG |
| 18 | Modules | ModuleLoad/Unload/Query/Enumerate/Suspend/Resume/Update/Configure; ServiceRegister/Unregister/Query/Invoke | T26/T32 |
| 19 | Runtime | RuntimeRegister/Unregister/Query/MarshalObject/UnmarshalObject/TransferBuffer/RegisterService/InvokeService/QueryService/RegisterExceptionHandler/RaiseException/CompleteException | T31 |
| 1A | Task | TaskCreate/Submit/Cancel/Wait/Query/SetPriority | T31 |
| 1B | Virtualization | VMCreate/Destroy/Run/MapMemory/InjectInterrupt | T37-VM |
| 1C | Crypto | CryptoRandom/Hash/Encrypt/Decrypt/Verify | T37-CRYPTO |
| 1D | Config | ConfigOpen/Read/Write/Subscribe | T37-CFG |
| 1E | Notifications | NotificationSubscribe/Unsubscribe/Wait | T23 |
| 1F | Firmware | FirmwareQuery; boot platform operations | T37-PWR |
| 20 | Resources | ResourceQuery/Claim/Release/SetQuota | T37-RES |
| 21 | Exceptions | ExceptionRegister/Unregister/Query/Complete | T11/T22/T32 |
| 22–7F | System extensions | reserved | T01 |
| 80–BF | Subsystem extensions | registered namespace | T21 |
| C0–EF | Vendor extensions | registered namespace | T21 |
| F0–FE | Experimental | development only, not stable ABI | T01 |
| FF | Reserved | no dispatch | core |

Slash abbreviations expand the prefix: `ProcessCreate/Open` means `ProcessCreate` and `ProcessOpen`. Not all operations in a family must be implemented to complete its initial task; unimplemented operations remain reserved and unavailable. Advanced operations require separate acceptance criteria and provider readiness. Security checks always apply independent of category number.

## Manifest capabilities and residency

Requested capability identifiers: EXCEPTION_HANDLE, EXCEPTION_OBSERVE, EXCEPTION_EMULATE, EXCEPTION_RESOLVE, INTERRUPT_HANDLE, INTERRUPT_DEFER, INTERRUPT_CONFIGURE, IPI_REQUEST, SYSCALL_REGISTER, SERVICE_REGISTER, SYSCALL_FILTER (optional, core policy only), EVENT_SUBSCRIBE, EVENT_PUBLISH, MODULE_AUTOLOAD. Add to existing capability model without renumbering existing values. No declaration grants itself. Core owns all protected tables; R0 trusted native modules may request narrowly scoped operations; R1 mediated and signed for sensitive capabilities; R2 uses sanitized IPC. Native callback bitness must match kernel.

Residency: Core permanent; Boot loaded/pinned; Device loaded/pinned while active; OnDemand passive service activation; Transient idle unload only after drain. Critical fault/IRQ/IPI/syscall entry and their dependencies are never pageable/autoloaded.

Use separate dispositions: exception (unresolved/retry/resume/deliver/terminate/fatal), IRQ (handled/not handled/defer/mask as controller permits), syscall (status plus result or pending token), event (delivered/coalesced/dropped with overflow indicator). Validate every completion against context, ownership and one-shot token. No arbitrary handler outcome directly sets CPU state.
