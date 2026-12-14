# Open mapping questions

Task 110A records the owner-approved direction and consolidated remaining
decisions in [`../design/OPEN_DECISIONS.md`](../design/OPEN_DECISIONS.md).
These historical mapping questions remain useful evidence and are not silently
resolved by the new baseline.

These questions are intentionally unresolved. They are the agenda for the
owner-led control-surface mapping gate, not implementation instructions.

1. Are the final primary labels `SAMPL` and `BROWSE` correct, or should the
   owner choose different display language? Older `SAMPLE`/`samples` labels
   are historical evidence only.
2. Which exact shifted F1–F8 assignments are approved for every workspace?
   Which existing contextual actions must remain exceptions?
3. Do F7/F8 own global contextual pagination, or do navigation/page controls
   retain that responsibility on specific workspaces?
4. How should generic descriptor pages, step pages, pattern banks, preset
   lists, device performance slots and contextual page metadata compose?
5. What is the approved physical P1–P8 ordering and how should empty/read-only
   cells be indicated with LEDs and display feedback?
6. Should optional P1–P8 pushes be commissioned? If yes, what capability and
   safety rules apply? They must not be silently aliased in protocol 1.3.
7. Which functions deserve dedicated edit/transport/navigation controls when
   the same action is also available contextually?
8. What are the owner-approved PANIC, stop, modal and focus-loss guarantees?
9. Which operations may be held or repeated, and which must be edge-triggered
   with confirmation (project close, delete, clear, preset apply)?
10. Which physical LEDs communicate selected, active, queued, unavailable,
    recording and error states, and what is the precedence policy?
11. Which recording/resampling sources and project/browser operations must be
    reachable without a mouse or text-entry dialog?
12. Should desktop defaults remain exactly the mappings in
    `docs/DESKTOP_CONTROLLER.md`, or only serve as a temporary test profile?
13. How should device-specific discrete operations (cloud selection, drum-slot
    selection, sample preview, effect insert) share F buttons with ordinary
    parameter editing?
14. Which device-specific parameter banks are musically primary for sampler,
    granular, drone, drums and effects, and which remain deep-page operations?
15. What is the accepted behavior when a required argument is unavailable:
    disabled fixed-position action, an explanatory overlay, or a selectable
    proposal editor?
16. Which hardware-revision-dependent controls are mandatory for the first
    manufactured bring-up, especially encoder pushes and encoder RGB?

## Future design gate

The owner should review `PHYSICAL_CONTROLS.md`, then fill
`MAPPING_WORKSHEETS.md` while checking the actual controller protocol and
manufactured harness. Only the resulting approved mapping should drive a later
implementation task. Physical bring-up, real audio/MIDI, visual acceptance and
subjective listening remain separate acceptance gates.
