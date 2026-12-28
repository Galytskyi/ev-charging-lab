# ocpp

The OCPP protocol that a station and the service speak over the WebSocket
connection of the station: the frames CALL, CALLRESULT and CALLERROR
(`frame.h`); the messages BootNotification, Heartbeat and
StatusNotification of OCPP 1.6J with the rules of their fields
(`messages_1_6.h`), read with `payload.h`; the times of the messages,
in UTC (`utc_time.h`); and the interface of the protocol of one version,
`IOcppProtocol` (`protocol.h`), which reads the frames of a station into
the events of a station of domain and writes events and answers back as
frames. OCPP 1.6J is its first implementation (`protocol_1_6.h`); OCPP
2.0.1 takes the same place later.

Uses domain, the standard library and the JSON library only: no network,
no HTTP, no clock. The station connections of infrastructure and
composition use it; domain, application and http do not.
