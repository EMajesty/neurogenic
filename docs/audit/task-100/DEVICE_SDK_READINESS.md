# Device SDK readiness after Task 101F

The internal source-level architecture now demonstrates registered stateless
and stateful effects, a polyphonic instrument, and an asset-backed production
sampler adapter. The common foundations cover explicit registration, factories,
prepare/activate/process/reset/deactivate/retire ownership, timed events,
identity-owned parameters, versioned state, immutable prepared assets and
descriptor-driven generic presentation.

Task 102 should package these internal contracts without freezing a binary ABI:

1. publish a supported source-level registration and factory facade;
2. provide effect, polyphonic instrument and prepared-asset examples;
3. add offline render, state round-trip, allocation and deterministic event
   validation utilities;
4. specify allocator/thread ownership and bounded admission manifests;
5. expose optional richer asset/editor capabilities separately from scalar
   parameters;
6. document compatibility negotiation and structure sizing for a future C ABI,
   without exposing C++ virtual tables across shared libraries.

Blockers to a public binary ABI remain: shared sampler voice ownership,
voice-local legacy synth modulation, shared synth-instance compatibility,
legacy preset/Scene adapters, and the fixed 16-device graph admission budget.
These do not block a provisional in-tree/out-of-tree source-level SDK.

Future consumers include granular instruments/effects, rolling live buffers and
the approved continuous-generation drone instrument. Continuous sources need
explicit activation, mute/solo, PANIC and bounded feedback semantics.
