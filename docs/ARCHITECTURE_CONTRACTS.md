# Consolidated interface contracts

Proposals, not proof of current implementation. Canonical task ownership is in TASK_INDEX.md. Legacy task IDs in the imported contract sections are historical only; use SOURCE_CROSSWALK.md to resolve them. If contracts conflict, the master roadmap precedence rules apply.

# Proposed implementation contracts for the first kernel-service milestones

These are deliberately constrained v1 design defaults, not verified existing declarations or approved ABI numbers. Apply to tasks O01–O05, H01–H08, C01–C04, T01–T08, R01–R08, D01–D06 and U05/U06. Preserve actual existing typedefs and APIs. Coordinate any changes to these contracts before assigning dependent tasks. The agent must not implement this whole document as one task.

## A. Handle and object boundaries (O01–O05)

- A process ID identifies a process but is not a capability. Preserve `UINT64 ProcessId` from `ProcessManager.h`; do not authorize based solely on a caller-supplied process ID. A handle is scoped to its owning process and resolves to a kernel-private object and rights record.
- Start with a bounded table, use a 64-bit opaque handle with a slot and reuse token or non-reused identifier. Reserve zero for invalid. The encoding is kernel-private, not a public bitfield contract. A reuse token is handle-manager metadata, not a generation in a managed allocation. Do not wrap a token into an already valid token; retire slots/return exhaustion if needed. Check both handle ownership and referenced object's current state. Do not expose kernel addresses.
- Proposed internal operations: `CreateObject(type, payload, destructor)`, `OpenHandle(process, object, requestedRights)`, `AcquireHandle(process, handle, expectedType, requiredRights)`, `ReleaseOperation(acquiredObject)`, `CloseHandle(process, handle)`, `DuplicateHandle(source, target, handle, reducedRights)` and `CloseProcessHandles(process)`. Names are placeholders; keep error code and ownership semantics. `AcquireHandle` pins the object until `ReleaseOperation`; dropping a handle does not terminate active operations. Object destruction occurs only after handles, registered waits and operations drain. Do not call destructor under the table lock.
- Proposed rights mask bits (per type may define additional rights): bit 0 QUERY, 1 READ, 2 WRITE, 3 WAIT, 4 SIGNAL, 5 DUPLICATE, 6 TRANSFER, 7 CONFIGURE, 8 REVOKE, 9 MANAGE. Unknown bits denied. An object-wide permission ceiling and per-handle rights must both permit the operation; grants add scope and expiry, not a way around the ceiling. Rights can be reduced but not elevated by duplication.
- Implement status distinctions: InvalidHandle, WrongType, AccessDenied, Expired, Revoked, Busy, CapacityExceeded, InvalidState, Unsupported, TimedOut, CircularReference, Deadlock, ClockUnavailable, OutOfMemory, and success. Do not assign global numeric values until O01 has checked existing status enums. Keep existing public return codes stable. Runtime adapters translate statuses into exceptions; kernel never throws language-specific exceptions.

## B. Shared allocation (H01–H07)

A block is opaque byte storage, not a CLR or JVM heap object. Share/move only page-backed allocations whose pages do not also contain unrelated private allocations. Use physical backing metadata for mapping/pin/DMA counts and kernel object manager for stale-handle protection. Suggested descriptor fields: `UINT64 BackingHandle`, `UINT64 RequestedBytes`, `ProcessId OwnerProcess`, `UINT32 ParticipantListIndex`, `UINT32 ControlFlags`, `UINT16 StrongProcessCount`, `UINT16 WeakProcessCount`. With normal 8-byte alignment and actual 64-bit ProcessId this proposal is 40 bytes, not 32. Use a separate owner-kind bit or state, not a magic process ID that can collide. Derive physical page count from backing; store recovery timers in separate records. Add compile-time sizeof/offset assertions only after verifying actual layout. If process capacity cannot fit UINT16 use UINT32. Do not squeeze independent counters into mutable flag bits.

### Proposed control word

| Bits | Meaning |
|---|---|
| 0–3 | State enum (below) |
| 4–7 | Policy enum: 0 default, 1 revocable, 2 protected, 3 explicitly transferable; review orthogonal policy bits separately |
| 8 | Transferable |
| 9 | Kernel custodian |
| 10 | Revocable access allowed by contract |
| 11 | Read allowed |
| 12 | Write allowed |
| 13 | Reserved for executable publication; reject executable shared data by default |
| 14 | DMA eligible (not DMA authorization) |
| 15 | Immutable |
| 16 | No swap |
| 17 | No dump |
| 18–31 | Reserved, zero in v1 unless assigned by coordinated revision |

Policy subfield values above are candidate policy profiles, not independent rights; if they duplicate bits 8 or 10, use only independent flags or document exact normalization. State updates under object lock, do not expose user setter. Mandatory zeroing before reuse is not an application-controlled option.

### State transition table

| Current | Trigger and condition | Next | Required effects |
|---|---|---|---|
| Owned | Owner exits/releases | Orphaned | Drop owner's participant, reject new claims until recovery policy runs |
| Orphaned | Valid protected strong holder remains | Owned / protected kernel custody | Authorize successor or retain backing; no forced timed reclamation of protected strong right |
| Orphaned | Only weak holders remain | Revalidating | Snapshot surviving participants, issue bounded interest request with recovery token |
| Orphaned | No valid retention/interest | Revoking | Reject new access |
| Revalidating | All decline or response deadline expires with none interested | Revoking | Cancel outstanding query; weak handles do not pin memory |
| Revalidating | At least one valid temporary-interest response | KernelCustody | Start fixed expiry once; issue scoped revocable access if authorized |
| Revalidating / KernelCustody | Authorized permanent owner accepted | Transferring -> Owned | Transactionally transfer charges and ownership; clear recovery record |
| KernelCustody | Expiry or all temporary interest released | Revoking | Close acquisition gate, send pending revoke notification |
| Owned | Explicit delete allowed by contract and no protected holder | Revoking | Revoke all affected access |
| Revoking | Mapping/pin/operation/device cannot yet drain | Quarantined | Retain physical pages; retry after verified quiescence |
| Revoking / Quarantined | All access proven quiescent | Clearing | Invalidate stale handles, zero actual page-backed storage |
| Clearing | Zeroing successful | Reclaimed | Release backing and notify through detached event token |

States: Uninitialised=0, Owned=1, Orphaned=2, Revalidating=3, KernelCustody=4, Transferring=5, Revoking=6, Quarantined=7, Clearing=8, Reclaimed=9. Treat reclaim as terminal. No transition from reclaimed back to owned. No strong acquisition from revoking onward. Store a separate recovery operation token to reject stale asynchronous replies, not a managed object generation. Do not allow an owner to delete another process's protected strong claim unless the contract expressly permits revocation.

### Participant rules

Maintain unique `(object identity, ProcessId)` entry; one process can have flags for multiple categories but is counted only once per category. A grant allows acquisition but does not itself count as retention. `RetainStrong`, `ReleaseStrong`, `RegisterWeak`, `ReleaseWeak`, `BeginBorrow`, `EndBorrow` are proposed internal operations. Repeated same-category retain is idempotent (no increment); release when absent returns InvalidState or documented idempotent result; choose one and test. Multiple simultaneous borrows may need separate operation tokens but not multiple process entries. Use reverse list per process for exit cleanup. Kernel cannot infer how many local pointers exist. Runtime aggregator serializes first-interest acquisition and last-interest release. Use no untrusted user callbacks in core cleanup.

Example test: process A creates 4 KiB; B and C hold weak interest. A exits; B confirms temporary interest, C declines; kernel retains for fixed configured interval. B cannot renew by repeating confirmation. Expiry revokes B mapping, drains outstanding uses, clears all backing pages and delivers memory-cleared event. A late reply carrying the old recovery token must not mutate a newly allocated object. Test owner exit with protected strong holder independently: it survives the weak custody deadline. Test hardware DMA timeout independently: quarantine survives deadline until device stops. Clock failure is never a reason to grant indefinite new access or free unsafely.

## C. Typed IPC and marshalling (C01–C04, T01–T08)

Proposed v1 wire primitives: little-endian fixed-width I8/I16/I32/I64/U8/U16/U32/U64/F32/F64, BOOL8 (0 or 1), UTF8 (length plus bytes), byte buffer, bounded record, typed resource handle, opaque runtime handle. Register fixed system types for process, thread, event, async operation, file, shared memory, timestamp, duration, error and callback. Reserve type zero as invalid. Runtime-specific IDs are provider-scoped; do not treat a declared CLR/JVM namespace as verified provenance. Register size, alignment, layout version, flags, schema and provider identity once. Use 32-bit type IDs, preferably an 8-bit namespace plus 24-bit index after reviewing existing IDs. Type IDs never authorize operations.

`SystemValueV1` proposal: `UINT32 TypeId; UINT32 Flags; UINT64 ValueOrHandle;` (16 bytes). Scalar contents use defined encoding; variable-length data uses validated buffer handle plus offset/length in a separate bounded record, not pointer. Mode field bits 0–3: Copy=0, Blit=1, Marshal=2, Borrow=3, Share=4, Move=5, Proxy=6, Construct=7. Flags: bit 8 null, 9 readonly, 10 optional. Reject unknown bits, invalid combinations (e.g. null with nonzero payload for mandatory value), unknown type, overflow of offset+length. Define padding bytes to be zero on outbound copies. A registered record layout is not arbitrary managed object layout.

IPC message header should carry interface/version, operation ID, argument count, bounded byte length, request/correlation ID and attachment count. Kernel stamps trusted source process and transition context; never use caller-provided identity as authority. Choose explicit message/attachment limits in C01 (proposed defaults 4 KiB inline, 16 attachments; larger data via buffer handles). If queue full, return WouldBlock/CapacityExceeded or a timed wait, not unbounded heap growth. Attachments stage before publish; if message cancelled or receiver exits, rollback or release the staged ownership; never silently lose a move. Transfer exclusively owned pages without copying only if same representation, separate lifetime and authorized destination; otherwise marshal/copy into receiver-owned memory. No mutable metadata rereads from user memory.

### Ownership graph and wait graph

For persistent owning exports define directed edge `holder domain -> owning domain`. On insertion of a NEW edge, search from destination to source; if reachable, reject CircularReference. Check and insert in one graph transaction. Existing edge increments bounded edge usage only when a distinct exported object/ownership relationship needs it; unique process retention count does not grow with local pointers. Remove edge only when last associated relationship ends. For conservative process-domain mode, same-process relationships remain runtime-local, cross-process cycles are denied even when actual object graph might be acyclic. Do not confuse ordinary request/reply, copy, weak reference or scoped borrow with strong ownership. Separate wait graph detects synchronous execution deadlock; callback back to caller can be legal if nonblocking or reentrant and authorized. Mark nested calls with root and parent context and depth; no privilege inheritance. Graph work exceeding budget fails closed, never claims cycle-free by default.

### Runtime adapter boundary

R2/user library factory accepts a typed value/handle and constructs actual `System.Object` / `java.lang.Object`-derived wrappers within appropriate runtime. Thread wrapper may represent a kernel thread without pretending it is a managed scheduler thread; async operation maps to TaskCompletionSource/CompletableFuture bridge, not a kernel thread per operation. Externally backed managed buffer wrapper (e.g. memory owner or MemorySegment) may own allocation without making it a moving GC object. Kernel fills only validated flat output records or buffers. If record contains managed references, adapter does assignments with its GC barriers. No managed constructors or arbitrary JIT in privileged code. Cached conversion plan/stub must key on schema/version/ABI/provider lifetime, not just type name; dynamic rights revalidated at use.

## D. Native service families and module contract (U05/U06, D01–D06)

Do not enable public syscall entry until U04 verifies a real user transition and return context. Native service registry owns ID assignment; no collision with interrupt vectors or compatibility syscall numbers. Start with these groups and add per-operation scoped authorization and typed handles as the relevant subsystem lands. Do not implement a group before prerequisites.

| Group | Initial operations | Owner |
|---|---|---|
| Process/thread | query self, exit, create, wait, yield, sleep, query thread | ProcessManager/ThreadManager |
| VM | reserve, commit, decommit, protect, release, query | VMM |
| Object | query type/rights, close, duplicate, wait | ObjectManager |
| Event/time | create/signal/reset/wait, monotonic clock, deadline | scheduler/time |
| Files | open/read/seek/query/enumerate/close; unsupported write explicit | VFS |
| IPC | endpoint/create/connect, send/receive/reply, cancel, subscribe | IPC |
| Shared memory | create/map/unmap/retain/release/borrow/move/claim/interest reply | SharedMemoryManager |
| Runtime | register/query features, heap region registration, telemetry, event response | MRI |
| Code | allocate authorized RW region, publish RX, revoke | VMM/code publication |
| Driver | query/configure/submit/cancel/completion via authorized broker | Driver manager |

Driver/module descriptor should carry explicit size and ABI major/minor, module identity/version, machine and word size, requested logical layer, required services/dependencies, capabilities requested, supported callback table size. Signature/manifest verification happens before executing code. Major mismatch denies; compatible minor handled by size/version rules. Never trust binary flags as privilege. Lifecycle: Discovered -> Validated -> Initializing -> Active -> Suspending -> Suspended -> Active; Active/Suspended -> Draining -> Unloaded; failure -> Failed or Quarantined. Init rollback reverses registrations; unloading rejects new work, waits for callbacks, stops IRQ/DMA and frees mappings only after proof. Update stages replacement and checks dependencies/ABI before switching, cannot run old and new owners of same exclusive device simultaneously. No self-unload from callback. R0/R1 direct interfaces are trusted code, not hardware sandbox, and cannot mutate core GDT/page/syscall tables through supported APIs. R2 gets scoped brokered operations through isolation, and cannot install a raw IRQ handler or access kernel address space.

## E. Runtime/GC coordination (R01–R08)

Runtime registration must be keyed by authenticated process plus instance ID, with separate family, ABI, memory model and capabilities. Generic heap classification is advisory and can change per region (young, surviving, old, large, pinned, frozen, metadata). Generation ID belongs to registered heap region/provider, NOT shared opaque allocation. Distinguish physical residency/committed/reserved/pins verified by VMM from object reachability, pause, promotion and reclaim estimates reported by runtime. Rate-limit reports. Pressure messages include request token, desired released bytes, urgency, monotonic deadline. GC may decline or report partial progress. Validate actual physical pages returned; GC collecting objects does not guarantee decommit.

Coordinator is a worker or logical work queue, not a GC inside kernel. Register worker thread identity and bound priority/CPU budgets, never accept unlimited priority from self-label. Avoid starving mutator or GC; mandatory collection not delayed for cosmetic scheduling. Never stop all runtimes or force safepoint by suspending arbitrary thread. Start with mock adapters; add real runtime ports only after native ABI, faults, TLS, filesystem, VM, time and code publication exist. Benchmark actual bytes reclaimed and latency percentiles with raw results, not theoretical promises.


---

# Shared implementation contract (proposed v1)

Read this and the task file together. The user requirements below are binding; proposed details may be changed only by the coordinating agent before dependent tasks begin. Keep existing internal types/status APIs unless migrating all callers; new public wire types use `LibCommon/FixedWidth.h` aliases (inspect actual spelling). Do not conflate an internal enum with its serialized representation.

## Security and execution domains

- R0 core is the sole owner of GDT/LDT/TSS, IDT/vector/trap configuration, translation tables and root registers, syscall entry and dispatch tables, trust and capability state. No public raw pointers or write capabilities for these. All modifications through typed core APIs. Reserve physical pages containing these structures, including aliases and DMA access. CPU APIs are allowlisted operations, not arbitrary register writes.
- R0 driver: broad scoped services, trusted native code. R1 driver: extended scoped device/IRQ/memory/service access. Both must be native 64-bit on x64/ARM64/RV64; native 32-bit on retained x86. R2: privileged user process, 32/64-bit where real backend supports it; asynchronous selected events, scoped operations and native syscall service registration. R3: ordinary applications. Default deny; ring ceiling AND verified identity/trust AND approved capability/scope AND live authorization, never signature alone.
- Initial R0/R1 share supervisor execution (CPL0/EL1/S-mode), R2/R3 use user execution (CPL3/EL0/U-mode). API restrictions are not a security sandbox against malicious supervisor code; never claim otherwise. R1/R0 strong isolation is a later optional monitor/compartment design. R2 hardware access is denied unless CPU mapping and DMA isolation are proven; lack of IOMMU requires trusted kernel bounce-buffer mediation, not raw device programming.
- R2 registers services only for the running kernel's **native caller CPU ABI** (x64 on x64, x86 on x86, etc.), not compatibility caller ABI. A 32-bit R2 host may implement a native logical service via fixed-width IPC once both host and native dispatch are working. R1/R0 can register explicitly approved compatibility providers when corresponding adapters are implemented. Keep caller ISA/width, syscall personality (`SyscallAbi::NativeMyOS/Linux/Windows`), provider architecture and native function convention separate. No implied Linux/Windows ABI semantics from ELF/PE.
- Initial ABI convention: x86 Cdecl, x64 Microsoft x64, ARM64 AAPCS64 with compiler-compatible platform rules, RV64 psABI (LP64D only when supported). Native pointers/function tables only within a compatible trusted address space. R2 uses IPC with sanitized copies/handles. Do not enable any entry path until its tests and readiness gate pass.

Implementation and activation are separate decisions. Passing an implementation prerequisite permits building the dependent mechanism only; it does not authorize user entry, syscalls, privilege transitions, driver permissions, DMA, page-table ownership, memory-isolation changes, SMP, or interrupt-source activation. These operations remain disabled until architecture-applicable runtime and security evidence, ownership/lifetime checks, and explicit activation gates pass. Capability evidence is scoped to the exact architecture and capability and cannot grant authority.

## Shared public ABI

New headers under proposed `LibCommon/DriverABI/`; internal implementation `LibKernel/System/Drivers/`. Prefer separate `LibKernel/System/Events/` and `LibKernel/System/IPC/`. Existing `Processes`, `Interrupts`, `Memory` remain authoritative. New common structures: little-endian, explicit `u8/u16/u32/u64`, no bool, compiler bitfields, UINTN, pointers, STL or C++ vtables in wire structs. Align public fields explicitly, assert size/offset in both 32/64-bit builds. Serialized structures parsed via bounded reads, not arbitrary pointer casts. `Size` and version first for extensible records; ABI major must match, minor/size negotiate known prefix; reserved fields zero; unknown required flags reject. IDs are 16 opaque bytes (GUID byte encoding defined once); handles u64 (zero invalid; no kernel pointer; no stale reuse). Native table pointer fields deliberately architecture-specific and validated separately. Public statuses explicit u32; use translation helpers from existing internal statuses.

- Manifest: magic `MYDR`, version 1, header size, total size, driver/publisher GUID, version 4×u16, ABI min/max, format/ISA/width/function ABI, requested ring/type, flags, offsets/counts for UTF-8 name, capabilities, dependencies, offered interfaces, device matches. Manifest max 64 KiB, each array max 256, strings max 1024 bytes. Check offset+length and count×stride, alignment, non-overlap, duplicates, required entries; reject unknown required flags. `.drvmeta` PE section or ELF note/section located via validated headers; ELF stripped images require agreed loadable note convention. Use custom PE Subsystems 0x4D01/02/03 and ELF OSABI 0xE1/E2/E3 as **project conventions** only; do not infer privilege from them or assume toolchain support. Driver manifest requests privilege, signed policy grants it.
- Native driver entry: `DriverEntry(load_context, kernel_api, out_driver_interface) -> DriverStatus`; tables start with size/version, copied into core record, callback addresses must point into verified executable ranges. Mandatory lifecycle operations Initialize, Start, Stop, Unload, Query, Configure, Suspend, Resume, Update; unsupported optional functionality reports NotSupported. Device Attach/Detach, QueryInterface and Notify conditional on manifest. R2 host receives equivalent versioned requests rather than kernel calls into user pointers. Entry must not publish services or acquire untracked resources; Initialize acquires tracked grants; Start then publishes atomically.
- Driver record kernel-owned: package identity, module (image), instance handle, assigned ring/trust, private context (native only), state, grants, owned resources, dependencies, offered services and active-call references. Device instance separate; one provider can own many bindings. States Discovered -> Verified -> Loaded -> Initialized -> Running; Running -> Quiescing -> Suspended or Stopped; Suspended -> Running; Stopped -> Unloaded. Updating is a transaction state; Failed/Quarantined retained until safe cleanup. Unload is not forced. No new dispatch after quiescence starts; reference admission/closing serialized; callback outside manager locks; callback self-unregister deferred/rejected. Never free live code or still-device-owned DMA. Return Busy/NotSupported rather than unsafe reclamation.
- Public status vocabulary: Success, InvalidArgument, NotInitialized, NotSupported, AccessDenied, InvalidHandle, Busy, CapacityExceeded, OutOfMemory, VersionMismatch, InvalidImage, TrustDenied, DependencyMissing, Timeout, Cancelled, ProviderUnavailable, BufferTooSmall, Conflict, InternalError. Names may adapt to existing style. Output handles cleared on failure; size queries return required size; preserve failure specificity.

## Capability and registration namespaces

Proposed numeric IDs: 0x0008xxxx event family (0001 Subscribe, 0002 Handle, 0003 Publish, 0004 Filter, 0005 Authorise, 0006 Synchronous); 0x0009xxxx syscall (0001 Invoke, 0002 RegisterNative, 0003 RegisterCompat, 0004 Filter); 0x000Axxxx CPU (0001 Query, 0002 Affinity, 0003 PrivilegedOperations, 0004 Power); 0x000Bxxxx address space (0001 Query, 0002 Manage, 0003 BroadPhysical, 0004 DescriptorRequest). Other families 0x0001xxxx memory, 0x0002xxxx hardware/DMA/IRQ, 0x0003xxxx process/thread, 0x0004xxxx VFS/block, 0x0005xxxx services/objects/IPC, 0x0006xxxx security, 0x0007xxxx firmware/power. Existing `CapabilityType` enum has different values and u8 storage: preserve existing grants and explicitly map at the boundary; never cast new IDs into that enum. One policy registry, one authorization authority. Grants bind authenticated principal, capability ID, allowed operations, resource scope, expiry, revocation, policy epoch. Kernel reads monotonic clock. No ambient delegation, grant inheritance or trusting caller-supplied IDs.

Trust levels proposed: Unverified, Development, SignedPublisher, TrustedPublisher, TrustedKernel, PlatformAuthority. Initial production defaults R2 TrustedPublisher, R1 TrustedKernel, R0 PlatformAuthority; specialist certificate usages for compatibility syscall, security/filter/firmware/broad memory. Development mode isolated and explicit, never silently bypasses production. No crypto stub returning success. Certificate validation/key policies and trusted time are prerequisites, not assumptions.

## Service and event contract

Service key = namespace GUID + service ID + operation ID + caller ISA/width + syscall personality + interface major version. Native generic dispatch initially through a core operation (no driver picks raw syscall number); optional direct number assignment later under core ownership. Registration stores owner, target ABI, flags, max input/output (default 64 KiB), required caller permission, schema ID, endpoint and lifetime. Registration authority and caller invocation authority are separate checks. R2 cannot filter or authorize other callers' syscalls. R1/R0 approved filters return typed decisions only; immutable original caller/snapshot, validated working request, kernel-owned return context. Mandatory security validation after redirection; no arbitrary SP/IP/flags/control state or privilege changes. Distinct handler key from existing `SyscallAbi` enum; no early exposure of vector 0x80.

Events use versioned ID + scope + mode Observe/Handle/Filter/Authorise + delivery flags + payload schema + priority + owner endpoint. R2 observe/handle approved scoped events asynchronously; cannot authoritatively emit core events, override policy, or receive raw frames. R1/R0 synchronous/filter/auth only specific approved operations at allowed execution context. Stable deterministic order (priority then registration ID), bounded queues (default 64 entries per subscription, payload max 256 bytes for IRQ-safe fixed records), lost-count/overflow policy; no blocking, dynamic allocation or general IPC at hard IRQ. Core handles hardware acknowledgment and exception return; delegated fault service receives sanitized details, not writable trap frames. Kernel makes final decision; security event timeout denies, notification overflow records loss; no promise to preempt a hung native callback safely.

## Agent execution rules

Read `00-BASELINE.md`, this contract, assigned task, dependency outputs and referenced headers. Work one task per branch/commit; check `git status`, do not reset user changes. Do not implement dependent tasks speculatively. If a dependency is missing, report BLOCKED and implement only independently testable interfaces/fakes explicitly allowed. Add sources to appropriate `.vcxproj` and filters if present; coordinator merges project-file edits and `Kernel/Kernel.cpp` KTest call sites. Prefer per-task test helpers in separate translation units with one small registration call. No new hosted/Windows dependencies, no stubs reporting success, no relaxing current checks. Use bounded capacities with explicit failure; no callbacks under manager/security locks; document lock order, preemption/IRQ context, resource ownership and failure cleanup. Actual build commands use installed Visual Studio Developer shell/MSBuild, not dotnet msbuild for VC++ if props missing. Use QEMU TCG/q35/OVMF x64 max/qemu64 serial KTests; preserve both XSAVE/FXSAVE paths; unvalidated ARM64/Win32/RV64 report unsupported or compile-only as appropriate. Report exact commands/results; SKIP includes reason. Each task ends with changed files, tests, unsupported paths, follow-up blockers and a precise completion statement; update task status in your own PR, not unrelated historical docs.


---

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

## x64 vector dispositions currently implemented

All vectors 0–31 enter the fatal kernel-exception path; the kernel reports the vector and error code, and #PF also reports CR2. IST assignments are vector 8 (double fault), 2 (NMI), 18 (machine check), and 14 (page fault). The exact exception slots are:

| Vector | Meaning / disposition |
|---:|---|
| 0–8 | #DE, #DB, NMI, #BP, #OF, #BR, #UD, #NM, #DF — report and halt |
| 9 | Legacy coprocessor-segment-overrun slot — unsupported; report as reserved/unsupported and halt |
| 10–14 | #TS, #NP, #SS, #GP, #PF — report and halt |
| 15 | Reserved — report as reserved/unsupported and halt |
| 16–21 | #MF, #AC, #MC, #XM, #VE, #CP — report and halt |
| 22–27 | Reserved — report as reserved/unsupported and halt |
| 28–30 | #HV, #VC, #SX — feature-dependent; report and halt if delivered |
| 31 | Reserved — report as reserved/unsupported and halt |
| 0x20–0xFE | Dispatcher slots; 0x30 is the local timer, 0x80 is reserved for the disabled syscall ABI. A dispatch error is reported and halts; the syscall vector is not a user-callable gate. Hardware-source ownership and acknowledgment remain subject to I02. |
| 0xFF | Local-APIC spurious vector — return without EOI or handler dispatch |

  This is the current x64 disposition, not a promise that every processor-specific exception is enabled or recoverable. All installed IDT gates remain ring-0 only. ARM64 has an I05 GICv3-compatible EL1 vector/dispatch path and discovers controller regions from FDT or, when unavailable, the validated ACPI MADT; the GICv3 ACPI path, exception-frame resume, and virtual-timer IRQ have passed the latest QEMU run. The BSP virtual-timer PPI is the only enabled source, and unexpected exceptions/interrupts fail-stop. The required controller policy is GICv3 first with a validated GICv2 fallback when v3 is unavailable; this fallback is not implemented yet. GICv1 and SMP routing remain unsupported. RISC-V `scause`/`stval` causes are design references only; no RISC-V exception/interrupt backend is enabled.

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
