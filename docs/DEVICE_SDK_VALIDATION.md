# Device SDK validation

The validator checks stable type/factory presence, host parameter validation,
duplicate IDs and the event ceiling. With a manifest it checks SDK 0.1 and the
compiled type identity. Examples also exercise lifecycle, NDS2 capture, finite
offline PCM and WAV production.

This detects declared metadata errors and tested ownership paths. It does not
prove absence of arbitrary locks, syscalls, priority inversion, denormal
slowdowns or every allocation. Sanitizers and allocation probes complement it;
physical listening and hardware timing remain separate.

Device CI should run deterministic variable-block renders, state/migration
fixtures, ASan/UBSan, focused TSan, and committed PCM comparisons.
