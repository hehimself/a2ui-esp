# Architecture and roadmap

## Goal

Turn a small ESP32 touchscreen into a reusable, native AI interface. An agent
can create a context-specific screen, update its data and receive selections
from the user. The same renderer can serve a personal assistant, a coding agent
or a simple model-backed application.

## Interfaces

| Layer | Responsibility | Candidate standards |
| --- | --- | --- |
| Device | LVGL rendering, touch, local clock, audio, power | ESP-IDF |
| UI description | Layout, data and interaction events | A2UI |
| Transport | Pairing, sequencing and delivery | USB initially; authenticated WebSocket |
| Connector | Sessions, turn events, tools, approvals, capability negotiation | ACP, AG-UI, OpenAI-compatible APIs |
| Agent | Reasoning, memory, skills and tools | Any supported agent adapter |

[OpenCharm](https://www.opencharm.dev/#how) illustrates a reusable companion
connected to a daemon beside the agent. Its approach to backend integration
complements the A2UI protocol's native UI descriptions. We use a similar
architectural boundary while designing an original on-device interface.

## AG-UI integration direction

[AG-UI](https://docs.ag-ui.com/concepts/architecture) complements A2UI. AG-UI
standardizes the interaction between a frontend and running agents, including
run lifecycle, text, tool-call events and state snapshots/deltas. A2UI describes
the visual component tree, data bindings and user actions. The host connector
is the boundary that joins these concerns.

```mermaid
flowchart TD
  A[Agent backend] <--> C[Host connector]
  C --> E[Run and tool events]
  C --> U[A2UI messages]
  E --> S[Local status shell]
  U --> R[Native LVGL renderer]
```

An AG-UI adapter should consume its typed event stream on the host. A2UI
surfaces can flow through the documented AG-UI integration, while the
connector maps authoritative lifecycle events into a separate, bounded
device status channel. The ESP32 should process validated A2UI messages
and normalized status events over the selected device transport. Agent
credentials and HTTP streaming remain on the host.

| AG-UI event | Planned local behavior |
| --- | --- |
| RUN_STARTED | Show the agent working state |
| TOOL_CALL_START / TOOL_CALL_END | Track active tool calls |
| TEXT_MESSAGE_CONTENT | Accumulate a bounded reply or speech segment |
| STATE_SNAPSHOT / STATE_DELTA | Reconcile connector-owned agent state |
| RUN_FINISHED | Display confirmed completion |
| RUN_ERROR | Surface an error and restore eligible controls |

Touch actions retain their A2UI identity. AG-UI session and run IDs are mapped
by the host. ACP remains useful for existing local coding agents, while
OpenAI-compatible APIs provide a simpler model-only path. The current USB
implementation has the A2UI and local touch state foundations. The live AG-UI
adapter and lifecycle transport are planned.

## Native UI direction

The implemented OLED shell combines an animated orbital standby mark,
a subtle perimeter status ring, apricot primary controls, warm-white headings
and muted slate panels. A single foreground surface occupies the safe central
region with large touch controls and scrolling for longer content. The local
shell currently distinguishes standby, generated interfaces and pending touch
actions. Listening, tool progress, speaking and input states will use verified
agent lifecycle events as the connector develops.

Examples of agent-generated experiences include an interactive quiz, choosing a
meeting time, progress summaries, sensor readings and simple confirmation
questions. Remote tool approvals require their own trusted event path.

## Next milestones

1. Measure the first firmware on the Waveshare 1.75C, including touch, layout,
   memory, latency and display refresh.
2. Publish the exact embedded catalog schema and add conformance fixtures,
   stable incremental rendering and additional controls.
3. Implement a paired network connection and microphone/speaker integration.
4. Implement AG-UI event streaming and an ACP adapter for existing compatible agents, preserve their
   permissions and session lifecycle, and map actual events to local UI states.
5. Add capability-discovered board profiles and a desktop simulator.

## Research

- [A2UI](https://a2ui.org/) and [GitHub](https://github.com/a2ui-project/a2ui)
- [Google's A2UI introduction](https://developers.googleblog.com/introducing-a2ui-an-open-project-for-agent-driven-interfaces/)
- [A2UI v1.0 specification](https://a2ui.org/specification/v1.0-a2ui/)
- [OpenCharm architecture](https://www.opencharm.dev/#how)
- [OpenCharm source](https://github.com/opencharm-labs/opencharm)
- [AG-UI architecture](https://docs.ag-ui.com/concepts/architecture)
- [A2UI integration with AG-UI](https://a2ui.org/guides/agent-integration/#ag-ui-and-copilotkit)
- [Agent Client Protocol](https://agentclientprotocol.com/)
- [Waveshare board support](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75C)
