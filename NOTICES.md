# Third-party notices

This project targets the TEAC CX-650R. It has no claimed manufacturer affiliation. The service manual used for circuit tracing was the CX-650R manual, PDF pages 36–37.

The standard footprint files included with the KiCad project are from the [KiCad Libraries contributors](https://www.kicad.org/libraries/license/). They are distributed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) with the [KiCad library exception](https://www.kicad.org/libraries/license/). The standard footprints are included as a project subset. The custom U608 plug and CX650R symbols are project-specific.

The firmware build uses the [Arduino AVR core](https://github.com/arduino/ArduinoCore-avr/tree/1.8.8). Source and build instructions for linking the sketch are provided in [firmware](firmware/). The core has its own licensing terms. The uploader uses a locally installed AVRDUDE. These development packages are not bundled.

The [simulation notes](simulation/README.txt) link to the MOSFET, TTL and MCU datasheets. The transistor models are fitted approximations for this application.
