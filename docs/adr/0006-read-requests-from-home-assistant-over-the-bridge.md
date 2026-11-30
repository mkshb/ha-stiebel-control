# ADR-0006: Read requests from Home Assistant over the event bridge

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

With the event bridge ([ADR-0005](0005-raw-can-frames-as-home-assistant-events.md)) an integration
sees every frame, but a value arrives only when this firmware polls it: settings hourly, after a
boot spread over up to 10 minutes (`STARTUP_MAX_OFFSET_MS`). An integration that starts or reloads
waits up to an hour for its last values. ADR-0005 left sending from Home Assistant open, because a
general "send frame" action lets anything in Home Assistant write to the heat pump and bypasses
`read_only`, the verified-writes flags of the model profile, the device limits and the read-back.

Facts:

- ESPHome user-defined API actions are called by Home Assistant (`esphome.<node>_<action>`); they
  need no "Allow the device to perform Home Assistant actions" option (that option is for the other
  direction).
- `readSignalRaw()` in `can_io.h` builds a read request (telegram type 1) for any member and index;
  the request manager already sends one every 500 ms, the bus scan one every 150 ms without errors.
- The WPL 09 request table has 107 entries.

## Decision

We will add the API action `elster_read` (fields `can_id`, `index`) to the package
`can_bridge.yaml`. It queues a read request; `canBridgeReadStep()` sends one every 250 ms with
`readSignalRaw()`. The answer reaches Home Assistant in the event of ADR-0005.

The action can only read: the firmware builds the frame, Home Assistant passes only the member and
the index. It refuses unknown members, this node (PC), indices outside 0–0xFFFF and every request
in passive mode (`disableCanRequests`). A request already queued is not added again; the queue holds
128 requests.

Writing from Home Assistant stays out of scope; it needs its own decision.

## Consequences

- An integration can fetch all values of a model after its start in about half a minute (107 × 250 ms).
- The bus carries up to four extra read requests per second while the queue is not empty, next to
  the two of the request manager.
- Anything in Home Assistant can trigger reads, never writes. Reads change nothing on the heat pump.
- The action name and its fields are a public interface; changing them needs a new ADR.

## Alternatives considered

- **A general "send frame" action:** also allows writes, bypassing every write safeguard.
- **Reads triggered by the firmware when Home Assistant connects:** the firmware would have to know
  which values the integration lacks; the integration knows that.
- **Waiting for the firmware's polling:** up to an hour without values after a reload.
