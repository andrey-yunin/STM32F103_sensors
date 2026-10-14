# CAN Protocol: 3. Application Layer

---

This document describes the application-level protocol for command execution, data transfer, and logging between the **Conductor** and **Executors** over the CAN bus.

## 3.1. Command Execution Flow

1. The Conductor sends a COMMAND with DLC=8 using the command-specific layout.
2. CAN Handler checks IDE, RTR, DLC, message type, source and destination.
   Invalid frames are dropped without ACK/NACK; accepted commands enter the
   Dispatcher queue.
3. Dispatcher receives the command and sends ACK to acknowledge reception
   for processing, then routes it to the service or domain handler.
   Unknown commands receive NACK UNKNOWN_CMD.
4. The handler checks parameters according to the command contract, including
   resource identifiers, value ranges and protection keys. Failure produces
   the corresponding NACK without executing the operation.
5. The service executes or enqueues the domain operation. The domain checks
   the current resource state before physical action.
6. Success produces optional DATA followed by DONE. Execution failure produces
   a terminal NACK; partial DATA may already have been sent.

```text
Invalid transport:       drop (no ACK/NACK)
Unknown command:         ACK -> NACK UNKNOWN_CMD
Invalid parameters:      ACK -> NACK command-specific error
Successful operation:    ACK -> [DATA...] -> DONE
Execution failure:       ACK -> [partial DATA...] -> NACK
```

DONE and NACK are alternative terminal outcomes. No further DATA belongs to
that transaction after either outcome. ACK alone does not indicate success.
Field meanings and parameter handling are defined by each command contract.

## 3.2. Sub-Payload Structures

As defined in `2_Frame_Format.md`, messages with `Message Type == 11` use the first byte of their payload to define a `Sub-Type`.

### `DONE` Sub-Payload (DLC = 8)

*   **Sub-Type**: `0x01`

| Byte(s)  | Field Name      | Description                                                 |
|----------|-----------------|-------------------------------------------------------------|
| `0`      | Sub-Type (`0x01`)| Identifies this frame as a `DONE` message.                    |
| `1-2`    | **Low-Level** Command Code | The 16-bit code of the command that has finished.           |
| `3-7`    | Status/channel/padding | Domain-specific channel/status bytes followed by zero padding. |

### `DATA` Sub-Payload (DLC = 8)

*   **Sub-Type**: `0x02`

| Byte(s)  | Field Name      | Description                                                 |
|----------|-----------------|-------------------------------------------------------------|
| `0`      | Sub-Type (`0x02`)| Identifies this frame as a `DATA` message.                  |
| `1`      | Sequence/Info   | Sequence, end marker, item marker, or command-defined info. |
| `2-7`    | Command-defined Data | 1 to 6 bytes of payload defined by the active command. |

`DATA` frames are command-scoped. A `DATA` frame does not carry a mandatory universal command code in its payload. The receiver binds `DATA` to the command through the active transaction context:

```text
ACK command X -> DATA... -> DONE/NACK command X
```

A receiver must not advance a job or service operation from an unmatched `DATA` frame. `DATA` received without an active transaction, after `DONE/NACK`, or after a closed discovery/service window is treated as unexpected, late, or stale.

**Sequence/Info Byte (Byte 1):**

*   **Bit 7**: End/complete marker when the command uses sequenced or per-item DATA frames.
*   **Bits 6-0**: Sequence number or command-defined info. For strict multi-frame streams this value increments according to the command specification; for independent per-item frames it may remain a constant marker such as `0x80`.

### `LOG` Sub-Payload (DLC = 8)

*   **Sub-Type**: `0x03`

| Byte(s)  | Field Name      | Description                                                 |
|----------|-----------------|-------------------------------------------------------------|
| `0`      | Sub-Type (`0x03`)| Identifies this frame as a `LOG` message.                     |
| `1`      | Log Level       | `1`=ERROR, `2`=WARN, `3`=INFO, `4`=DEBUG.                   |
| `2-7`    | Log Message     | 1 to 6 bytes of a UTF-8 encoded string. Log messages longer than 6 bytes will be sent as multiple `LOG` frames. |

## 3.3. Asynchronous Executor Events

Some Executors push events to the Conductor without a preceding `COMMAND` (no
active transaction). These events are delivered as `DATA -> DONE`:

```text
Executor -> Conductor:  DATA...  ->  DONE(cmd_code)
```

The `DONE` frame carries the event `cmd_code` in bytes `1-2`; the preceding
`DATA` frame is bound to the event through that trailing `DONE`. A receiver
must treat such a `DATA/DONE` pair as an unsolicited event, distinct from
request/response transactions.

Current event sources:

*   **LLD Executor (0x70)** — `LLD_TOUCH_EVENT (0x0704)`: liquid touch
    detected. Single `DATA` frame: `f_diff_hz (int32 LE)` at trigger moment +
    `state (uint8)` + reserved. Contract and packing: `5_Low_Level_Commands.md`
    (`0x0704`).

Low-level Executor command set (including LLD `0x0701..0x0704` and the
`0xE700..0xE702` NACK codes) is maintained in `5_Low_Level_Commands.md`.
