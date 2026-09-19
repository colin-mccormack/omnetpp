# AI Change Log

This is an append-only audit trail for repository changes made by AI agents.
Each entry records the local timestamp, model identifier, request summary,
completed work, and verification or remaining validation.

## Legacy note

- Existing content before the structured audit trail: `Generate .gitignore`
- Timestamp, model, and execution details were not recorded; they are unknown.

## 2026-09-15T21:58:43-04:00
- Model: Codex (GPT-5)
- Request: Require a log entry whenever an AI changes this OMNeT++ project.
- Completed: Added the mandatory append-only `AIUSE.md` rule and log format to
  `AGENTS.md`; added the corresponding verification checklist item; initialized
  this structured audit trail.
- Verification / pending: `git diff --check` is pending after this final log
  entry; no model or GUI behavior was changed.

## 2026-09-15T21:59:11-04:00
- Model: Codex (GPT-5)
- Request: Correct the verification status of the newly initialized AI audit
  trail after its final integrity check.
- Completed: Appended this correction; the prior entry remains unmodified to
  preserve append-only history.
- Verification / pending: `git diff --check` passed. No model or GUI behavior
  was changed.

## 2026-09-15T22:00:11-04:00
- Model: Codex (GPT-5)
- Request: Prohibit emoji use and require natural, non-canned AI communication.
- Completed: Added response-style rules prohibiting emoji characters and
  requiring direct, natural, task-focused language in `AGENTS.md`.
- Verification / pending: `git diff --check` is pending after this log entry;
  no model or GUI behavior was changed.

## 2026-09-15T22:00:27-04:00
- Model: Codex (GPT-5)
- Request: Record the completed integrity check for the communication-style
  update.
- Completed: Appended this verification-status correction without altering the
  prior audit entry.
- Verification / pending: `git diff --check` passed. No model or GUI behavior
  was changed.

## 2026-09-15T22:34:30-04:00
- Model: Codex (GPT-5)
- Request: Create an empty, non-INET OMNeT++ project file framework for the
  underwater harbor protection scenario.
- Completed: Added empty reusable-model and harbor-scenario directories and
  placeholder files; preserved existing files and their contents.
- Verification / pending: Confirmed all newly added model and scenario files
  are zero bytes; `git diff --check` pending. No model, configuration, or GUI
  behavior was added.

## 2026-09-15T22:34:47-04:00
- Model: Codex (GPT-5)
- Request: Record verification of the empty project-framework creation.
- Completed: Appended this verification update without changing the framework.
- Verification / pending: `git diff --check` passed; every newly created
  model and scenario file is zero bytes. No model or GUI behavior was added.

## 2026-09-16T13:43:52-04:00
- Model: Codex (GPT-5)
- Request: Record AI assistance for creating and troubleshooting a basic
  three-node, full-duplex cable simulation.
- Completed: Appended this audit entry only. Provided file-content guidance,
  build-environment diagnosis, and configuration/NED troubleshooting; model
  files were edited by the user, not by this AI.
- Verification / pending: User reported a successful build. No completed
  simulation run was verified by this AI; NED setup and Qtenv validation remain
  pending after the reported gate-reference correction.

## 2026-09-19T16:39:32-04:00
- Model: Codex (GPT-5)
- Request: Replace the custom cable model with an INET 4.6.0 Ethernet baseline
  and reserve an acoustic-interface extension boundary without changing INET.
- Completed: Declared the `inet` project dependency; replaced the active NED
  and INI scenario with three INET-based routers and a terminal host; added
  `AcousticReadyRouter` and the INET baseline record; removed the obsolete
  CableNode, CableLink, and CablePacket implementation.
- Verification / pending: Regenerated makefiles and built in the approved
  opp_env INET 4.6.0/OMNeT++ 6.4.0 environment. Cmdenv run 0 sent and received
  10 UDP packets with 10 delay samples. Qtenv visual inspection remains pending.

## 2026-09-19T16:40:48-04:00
- Model: Codex (GPT-5)
- Request: Verify the implemented INET Ethernet baseline through Qtenv.
- Completed: Performed a time-limited WSLg Qtenv startup check and recorded its
  result in the INET baseline verification record.
- Verification / pending: Qtenv initialized and resolved the INET NED files and
  image resources without an error. Human visual inspection of the rendered
  topology remains pending.

## 2026-09-19T16:42:44-04:00
- Model: Codex (GPT-5)
- Request: Preserve validation artifacts after the Qtenv startup check.
- Completed: Removed only the generated Qtenv state and incomplete result files
  produced by the time-limited GUI startup check; documented raw-result
  retention status in the INET baseline record.
- Verification / pending: The prior completed Cmdenv run remains evidenced in
  the recorded output, but its raw files must be regenerated before retention
  requirements are met. Re-run approval was declined; Qtenv visual inspection
  also remains pending.

## 2026-09-19T16:43:26-04:00
- Model: Codex (GPT-5)
- Request: Correct preservation of project state after Qtenv validation.
- Completed: Restored the pre-existing tracked `simulations/harborprotection/.qtenvrc`
  unchanged and corrected the INET baseline record.
- Verification / pending: No user-authored Qtenv state remains deleted. The
  completed Cmdenv raw result files still require an approved re-run; visual
  Qtenv inspection remains pending.

## 2026-09-19T17:05:00-04:00
- Model: Codex (GPT-5)
- Request: Correct the IDE INET project dependency after import.
- Completed: Changed the OMNeT++ project reference from `inet` to the imported
  Eclipse project name `inet-4.6.0` without modifying the INET checkout.
- Verification / pending: The dependency name now matches the reported IDE
  project name. Close and reopen the `omnetpp` project, then build it in the IDE.

## 2026-09-19T17:05:45-04:00
- Model: Codex (GPT-5)
- Request: Preserve the repository state after rebuilding for IDE diagnosis.
- Completed: Restored the tracked `src/omnetpp` executable to its pre-build
  version; no generated executable remains as a pending repository change.
- Verification / pending: `git status` confirms the generated executable is
  clean. The IDE dependency update still requires project close/reopen and build.
