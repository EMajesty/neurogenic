# Temporary performance checkpoints

Task 099 provides one application-owned, transient checkpoint for returning to
a known performance state. It is deliberately not a project snapshot, Scene,
backup, Undo stack, transport time machine, or copy of musical content.

## Captured scope and bounds

Capture copies only value state identified by stable project objects:

- the project generation;
- active and queued reusable `PatternId` launch targets;
- every track's stable `TrackId`, explicit mute and transient additive solo;
- each project macro's stable ID, source instance, value, and assignment
  ID/destination signature; and
- selected Scene identity, without copying or later recalling Scene contents.

The slot is bounded by the existing 32 mixer-track, 32 project-macro and 128
total macro-assignment limits. Pattern and Scene fields are scalar identities. It contains no events,
patterns, samples, PCM, active voices, recordings, controller profiles,
history, UI previews, or serialized project data. Capture replaces the prior
slot and creates no history entry or dirty-state change.

## Compatibility and restoration

The checkpoint belongs to one in-memory project generation. New/open/close and
recovery replacement invalidate it. Restore first validates the whole candidate:
the exact stable track set, referenced patterns, macro IDs/source instances,
macro assignment IDs/destinations, and selected Scene must still exist. A
failure changes no performance domain. This intentionally rejects structural
changes instead of redirecting by collection position or partially restoring.

Mute and solo are prepared through the existing timeline and mixer authorities.
Macro values are compiled through `PerformanceMacroService` and the existing
modulation publisher. Scene identity is restored only as selection; Scene
contents are not recalled, so editing a Scene after capture cannot overwrite
unrelated parameters during restore. Active voices, MIDI note ownership and
absolute transport position are never recreated.

While stopped, the captured active pattern is published on the next audio
callback. During playback, pattern convergence uses the existing launch
quantization and reports `restore-pending`; transport is neither restarted nor
rewound. Mute, solo and macro publication is immediate through the normal
bounded prepared command paths. The checkpoint remains available after restore.

Restore is rejected during musical-event recording, live erase, armed/active
audio or arrangement recording, and armed/waiting/recording/overdubbing
live-loop sessions. It never finalizes or redirects those owners. PANIC remains
independent and does not clear the checkpoint.

## History, persistence and ownership

Capture, restore and clear are transient performance operations and do not add
chronological musical-history entries. Restore of project-owned mute/macro
values marks the project dirty, without clearing a pre-existing dirty state.
Timeline adoption uses a validated transient commit that preserves the one
ordinary Undo/Redo stack. Musical content edits made after capture remain
unchanged. The slot is never serialized; save/reopen starts empty.

## Shared interaction

The semantic actions are:

- `performance.checkpoint-capture.v1`;
- `performance.checkpoint-restore.v1`; and
- `performance.checkpoint-clear.v1`.

They are discoverable and Performance-safe assignments for alternative clients
and controller profiles. In the Reference Controller V2 Performance context,
otherwise-unassigned F5/F6/F7 expose Capture/Restore/Clear and F8 reports status;
project-authored assignments take precedence. The production Performance page
uses the same actions and shows Empty, Captured, Pending, Incompatible, and
failure state. No controller wire ID or protocol behavior changes.

## Task 100 reliability clarification

Macro compatibility includes assignment destination, range, polarity, curve,
enablement, smoothing and discrete steps, not identity alone. Transient restore
rebases existing history snapshots for mute, solo, macro and launch state so a
later unrelated Undo or Redo cannot resurrect the experiment state. A no-op
restore does not dirty the project.

During playback a restored launch remains pending until the ordinary launch
boundary. Capture and clear are rejected while pending; repeated restore is
idempotent and revalidates the same checkpoint. A later explicit pattern launch supersedes it. Stopped restoration uses the same
launch transaction without rewinding transport. Project replacement invalidates
the checkpoint; no historical voices or MIDI ownership are restored.

## Real-time contract and limitations

Capture, validation, macro compilation and timeline preparation run on the
application thread. Audio callbacks receive only existing bounded immutable
publications; they allocate no checkpoint storage, lock no application mutex,
and perform no discovery or file I/O.

Task 101A replaced the former separate-queue compensation path with one bounded
prepared timeline/mixer/modulation transaction. Task 101B separates desired and
audio-active restoration: mixer, macro, solo, Scene identity, history rebasing,
and dirty-state adoption wait for callback acknowledgement. Cancellation
restores the prior desired timeline without an unchecked engine compensation.
Clearing after callback activation adopts the audible result and then leaves
the reusable checkpoint empty. The same transaction can now own future prepared
device-graph state.

The initial slot intentionally excludes routing-scene contents, FX state,
arbitrary instrument parameters, Performance-bank definitions, arrangement
playhead position and live voice state. Physical controller, audio and MIDI acceptance
remain NOT RUN.
