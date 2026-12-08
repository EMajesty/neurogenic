# Task 105B — CLAP instrument and parameter foundation

The experimental adapter now admits explicitly trusted CLAP 1.x plugins with a
single main stereo output. Effects must expose one main stereo input;
instruments may expose no input (or one stereo input). Surround, side-chain,
dynamic port layouts, graph admission, generic UI, project persistence, and
automatic scanning remain out of scope.

Parameter discovery is control-thread only and bounded to 512 parameters with
bounded CLAP names/modules. IDs are retained as CLAP stable IDs and runtime
events use normalized values mapped to the advertised finite plain range.
Note and parameter events are copied into a fixed 256-event callback buffer and
retain their sample offsets. State uses the existing 64 KiB opaque-state bound;
save publishes only after a complete successful write, and restore rejects
oversized or incomplete streams.

Host requests use a bounded sequence-number MPSC queue. Processing start/stop
remain audio-thread operations; activation, discovery, state, and teardown
remain control-thread operations. A callback cannot allocate, lock, perform
I/O, or reclaim resources.

The deterministic fixture covers stereo effects, zero-input instruments,
parameters, state, callback requests, malformed scanner metadata, timeout and
reap paths. Next integration work is 105C graph admission and 105D generic UI
and project persistence. Physical device and subjective listening checks are
not claimed by this validation.
