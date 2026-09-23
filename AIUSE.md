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
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Implement a parameterized acoustic battery network on the existing cable backbone.
- Completed: Added acoustic battery, channel, gateway, and result-sink modules; added acoustic NED/INI configurations, documentation, and build include configuration.
- Verification / pending: Initial build exposed and corrected a missing INET time-tag include; corrected build, NED validation, simulations, and Qtenv inspection remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Simplify the acoustic endpoint naming, configuration, and implementation.
- Completed: Replaced exposed gateway endpoint indices with dedicated gateway gates, derived battery IDs from vector indices, consolidated routes into one route map, and rewrote the acoustic module around readable generation, scheduling, range, and delivery responsibilities.
- Verification / pending: Build and simulation verification remain pending after the refactor.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix reported OMNeT++/INET acoustic module build errors.
- Completed: Used explicit `doubleValue()` conversions for numeric parameter comparisons and bound the UDP gateway socket with an explicit ephemeral-port argument.
- Verification / pending: The reported compiler errors were addressed; a full rebuilt model run remains pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix the HarborProtectionNetwork NED parse error reported at launch.
- Completed: Exposed a router-level acoustic gateway input gate and connected the network to it, replacing unsupported nested submodule gate references.
- Verification / pending: NED reload and build remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix the unconnected acousticGatewayIn setup error.
- Completed: Corrected the internal compound-module connection direction from the router input gate to the gateway input gate.
- Verification / pending: Network setup reload remains pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix the remaining router acoustic gateway connection setup error.
- Completed: Rewrote channel-to-router connections in explicit output-to-input direction.
- Verification / pending: Network setup reload remains pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Eliminate the repeated acoustic gateway setup failure.
- Completed: Removed conditional creation and conditional parent connections from the acoustic channel path, made router acoustic gateways present by default, and supplied safe acoustic parameter defaults.
- Verification / pending: NED reload and simulation validation remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix acoustic channel vector-gate index setup failure.
- Completed: Declared fixed gate-vector sizes for seven battery endpoints and three cable gateways.
- Verification / pending: NED reload and simulation validation remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Fix INET MessageDispatcher rejection of gateway UDP requests.
- Completed: Configured the router application dispatcher service mapping to route UDP service requests to its UDP submodule.
- Verification / pending: NED parsing, build, and simulation validation remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Resolve persistent MessageDispatcher UDP service rejection from the acoustic gateway.
- Completed: Bypassed the router application MessageDispatcher for the dedicated gateway and connected its socket gates directly to the router UDP application gates.
- Verification / pending: Build and acoustic simulation validation remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Correct the acoustic gateway UDP dispatch integration after direct UDP gates conflicted with the inherited router wiring.
- Completed: Restored the supported application-dispatcher path and applied explicit per-router UDP service mappings in the acoustic configuration.
- Verification / pending: NED reload and acoustic simulation validation remain pending.
## 2026-09-19T18:04:04-04:00
- Model: unknown
- Request: Remove repeated INET UDP gateway integration failures while retaining a custom acoustic model.
- Completed: Replaced per-router UDP gateway delivery with one custom acoustic host collector and removed the corresponding dispatcher configuration.
- Verification / pending: Build, NED reload, and functional validation remain pending; acoustic delivery is collected at the custom host rather than traversing INET Ethernet.
## 2026-09-22T14:18:16-04:00
- Model: unknown
- Request: Audit repeated acoustic model errors and prevent the unresolved router gateway setup failure.
- Completed: Confirmed the runtime error with the complete NED path and disabled the unused default router gateway, whose internal boundary connection had no external peer after the collector rewrite.
- Verification / pending: C++ debug build succeeds; NED setup and functional simulation remain pending after the required architecture redesign.
## 2026-09-22T14:25:00-04:00
- Model: unknown
- Request: Diagnose and eliminate the persistent acousticGatewayIn network-setup error while retaining the Ethernet topology.
- Completed: Reproduced the error with the current source and full NED path; removed the invalid, unused nested gateway boundary from AcousticReadyRouter and retained its Ethernet router behavior and acoustic coordinate parameters.
- Verification / pending: The pre-removal Cmdenv run failed at gateway setup as recorded; a post-removal NED setup check and the proper acoustic-to-UDP integration redesign remain pending.
## 2026-09-22T14:25:31-04:00
- Model: unknown
- Request: Continue correcting verified acoustic model launch failures without disabling metrics.
- Completed: Declared all custom battery, channel, and host-receipt signals in the corresponding NED types after Cmdenv reached t=0 and rejected undeclared signal emission.
- Verification / pending: Router gateway setup error is eliminated; post-signal-declaration Cmdenv validation and the required scalable Ethernet-host integration redesign remain pending.
## 2026-09-22T14:25:31-04:00
- Model: unknown
- Request: Fix NED syntax errors caused by metric declarations.
- Completed: Moved custom signal declarations from invalid post-gate positions into each module's parameters section.
- Verification / pending: NED reload and post-declaration Cmdenv validation remain pending.
## 2026-09-22T22:26:45-04:00
- Model: unknown
- Request: Replace the direct acoustic collector with 20 B status reports forwarded by r1-r2-r3 Ethernet routers to terminalHost, remove alerts, simplify the acoustic code, and make all batteries visible.
- Completed: Rewrote acoustic battery/channel/gateway responsibilities; removed the 64 B alert stream and unused collector; added optional router-resident UDP gateways, status-report metrics, conditional acoustic topology, and a row layout for battery[0..6]; documented the confirmed behavior and smoke-run evidence.
- Verification / pending: OMNeT++ 6.4.0 / INET 4.6.0 build succeeded; AcousticBatterySmoke run 0 with seed 12345 completed to 120 s and terminalHost received 42 UDP reports. Qtenv/WSL GUI verification and the 30-day configuration remain pending.

## 2026-09-22T22:57:57-04:00
- Model: unknown
- Request: Retain deterministic acoustic TDMA and per-sender PER, validate efficient static routes, improve custom-code documentation/readability, and make battery-to-backbone activity visible in Qtenv.
- Completed: Documented and refactored custom acoustic C++; added route-map validation and rejection configurations; added state labels and named frame animations; enlarged and spaced the battery GUI layout; recorded verification instructions and evidence.
- Verification / pending: Debug build and AcousticBatterySmoke run 0 (seed 12345) completed; four invalid-route configurations rejected at initialization as intended. WSLg/Qtenv human visual inspection remains pending.

## 2026-09-22T23:27:20-04:00
- Model: unknown
- Request: Replace the central acoustic queue with a water medium that broadcasts to all in-range nodes while retaining fixed per-battery TDMA, sender PER, and static intended-next-hop forwarding.
- Completed: Replaced AcousticChannel with AcousticMedium; moved TDMA queues and slots to batteries; added broadcast/receiver-copy/ignored-copy metrics and gateway filtering; updated NED, configuration, and model documentation.
- Verification / pending: OMNeT++ 6.4.0 / INET 4.6.0 debug build and AcousticBatterySmoke run 0 (seed 12345) completed to 120 s with 42 terminal UDP receipts. Qtenv/WSLg human visual inspection and invalid-route rechecks after this refactor remain pending.

## 2026-09-22T23:27:20-04:00
- Model: unknown
- Request: Preserve pre-existing Qtenv project state after acoustic simulation verification.
- Completed: Restored the generated last-configuration setting in the tracked Qtenv state file.
- Verification / pending: The workspace no longer contains that generated Qtenv state change; no Qtenv human inspection was performed.
