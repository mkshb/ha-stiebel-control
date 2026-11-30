# ADR-0005: Raw CAN frames as Home Assistant events over the native API

- **Status:** Accepted
- **Date:** 2026-11-30

## Context

The firmware decodes the bus and publishes entities through MQTT discovery. A Home Assistant
integration that decodes the Elster frames itself needs the raw frames. Today they are available
only from the MQTT frame stream (`can_debug.h`), a diagnostic tool that is off after every restart
and needs MQTT.

Facts:

- The ESP is already connected to Home Assistant through the native ESPHome API (`api:` in
  `common.yaml`, used by the `homeassistant` text sensors).
- ESPHome can fire Home Assistant events (`homeassistant.event`). Home Assistant accepts them
  without the "Allow the device to perform Home Assistant actions" option, but only with names that
  start with `esphome.`, and adds the `device_id` of the ESP (`homeassistant/components/esphome/manager.py`).
- The CAN bus of a WPL 09 carries 4 frames per second on average and at most 38 in one second
  (bus capture of 9 h, 30.11.2026).
- Home Assistant's recorder stores every event unless its type is excluded in `recorder:`.
- `canRxObserver`/`canTxObserver` in `can_io.h` had one slot, taken by `can_debug.h`.

## Decision

We will add an optional package `can_bridge.yaml` with the module `can_bridge.h`. It queues every
received and sent frame and, once per second while the API is connected, fires the event
`esphome.elster_can_frames` with the data field `frames`: a JSON array in a string, in the format of
the MQTT frame stream. One event carries up to 64 frames.

The frame observers in `can_io.h` become a small registry (`addCanObservers()`, three slots), so the
MQTT stream and the bridge can run at the same time. Both outputs share the ring buffer and the
JSON form (`can_frame_queue.h`).

The bridge only sends frames to Home Assistant. Sending frames from Home Assistant to the bus is not
part of this decision.

## Consequences

- An integration can read the bus without MQTT and next to the MQTT entities of this firmware; one
  ESP serves both.
- The event format is a public interface: `esphome.elster_can_frames` with `frames` in the format of
  docs/CONFIGURATION.md "CAN frame stream". Changing it needs a new ADR.
- Users of the package must exclude the event type from the recorder, otherwise about 86 000
  events a day go into the database. The package header and docs/CONFIGURATION.md say so.
- Static RAM of 4 KB for the queue when the package is installed; nothing without it.
- Frames that arrive while the API is disconnected are kept up to the queue size (256) and sent
  late with their original `t`; newer frames are dropped and counted in the log.

## Alternatives considered

- **The MQTT frame stream as source:** works, but needs MQTT, is a diagnostic tool and is off after
  every restart.
- **One event per frame:** up to 38 events per second at peaks; batching once per second keeps the
  event rate at one per second.
- **A text sensor carrying the frames:** every batch would become a state in the recorder and in the
  history of an entity.
- **A user-defined API action to send frames from Home Assistant:** not needed for reading; it lets
  anything in Home Assistant write to the heat pump and bypasses `read_only`. Left for a later
  decision.
