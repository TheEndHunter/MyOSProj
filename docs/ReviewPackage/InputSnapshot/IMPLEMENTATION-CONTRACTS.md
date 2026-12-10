# Historical design reference — read canonical contract first

The repository [ARCHITECTURE_CONTRACTS.md](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/ARCHITECTURE_CONTRACTS.md) and schema-v2 manifest supersede these original 6 December proposals. This retained text is not an active implementation contract if it conflicts with current task scope, notably x64 resume stack, ARM64 support and architecture parity.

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
