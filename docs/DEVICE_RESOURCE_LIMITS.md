# Device resource limits

SDK 0.1 admission is bounded:

- 32 authored instances per graph (raised from 16 because eight instruments
  with two effects each require 24);
- four prepared graph slots;
- 256 events per callback block;
- 512 parameters, 32 assets and 64 KiB opaque state per instance;
- 32 semantic performance slots per descriptor;
- 128 device types and 256 aliases;
- 32 retained immutable assets per prepared asset table.

The 32-instance ceiling bounds callback traversal; it is not an arbitrary graph
promise. Notes/releases share the event buffer with parameters. Overflow is
diagnosed, not silently reinterpreted. Segmented, priority-preserving admission
is required before increasing event capacity.

Delay storage, voices and PCM are prepared outside the callback. Active and
pending graphs may coexist. Future granular devices need explicit grain, voice
and asset budgets and cannot assume unbounded PCM retention.

The Task 103 kernel provides 16 parent voices, 256 active grains and at most 16
starts per sample. Duration is at most 1000 ms and density at most 1000
grains/second. Pool pressure rejects new grains and increments diagnostics; it
never steals existing grains or expands the host event buffer.

`synth.granular.v1` applies one strict 1–256 grain budget across its two clouds
(default 64). Active retiring grains remain charged; enabled clouds borrow idle
capacity, and a reduced over-budget pool admits nothing until natural
retirement restores capacity. It reserves one
kernel voice for explicit continuous generation and admits up to fifteen note
voices (default eight). Simultaneously requesting clouds receive deterministic
half-shares (A owns an odd remainder), idle capacity is borrowable, and callback
service order alternates per sample. It does not yet
provide weighted fairness among every voice or an engine-wide multi-instance
grain reservation. These are desktop-validated engineering limits, not G10
performance guarantees.

The Sound source picker copies only bounded descriptor metadata and the
project's bounded sample-slot inventory. It never publishes PCM or grain-pool
state. Listening-workflow PCM remains test-process data subject to declarative
harness aggregate budgets.

`fx.granular.v1` has the same 1–256 shared-grain bound and prepares one
eight-second stereo float history per instance: 3,072,000 bytes at 48 kHz,
plus two fixed kernel pools. `history-length` changes the readable region but
does not allocate. Expired grain addresses become silence. Multiple maximum
density instances require explicit workload measurement; admission is not an
unlimited host guarantee.

The Task 104C `RollingCapture` foundation defaults to an eight-second stereo
history and four preallocated eight-second stereo retained banks. At 48 kHz
this is 15,360,000 bytes per maximum-size capture instance. It exposes two
current retained slots; replacement can temporarily retain old immutable
versions in the other banks. Materialization copies at most 4096 frames per
callback by default and rejects requests when every non-current bank is owned.
Concurrent requests divide the budget each callback with rotating remainder
priority. An eight-second region completes in 94 callbacks alone or 188 when
two requests share the default budget. Desktop measurements were 24–26 us
median and 29–33 us p95 with 15,360,000 prepared bytes; these are not G10/N150
guarantees.

`synth.drone.v1` embeds storage for eight pitched voices and one independent
continuous voice; the authored default is four pitched voices. Each active
voice evaluates three oscillators, nonlinear shaping and three resonators per
stereo channel. Storage cannot grow in the callback. Multiple instances remain
subject to graph admission and measured callback budgets; desktop results do
not establish a G10/N150 maximum-density guarantee.

`synth.drums.v1` embeds 32 fixed voices (6,584 processor bytes in the measured
build) and 16 slots. A hit snapshots 14 effective values into its voice; all
224 authored destinations remain ordinary common-device parameters. Pool
exhaustion deterministically replaces the oldest voice. The device performs no
callback allocation, and its initial desktop benchmark reported no deadline
overruns for 64/128/256-frame blocks through 32 admitted hits. This is not a
physical G10/N150 capacity guarantee.
