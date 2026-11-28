# SensorSuite
## About
This was a project which encapsulated my transition into embedded work. Within this project I learnt how to make wiring diagrams, low-level/baremetal programs and design OTA systems. 

## AI Disclaimer
AI was not used aside from helping me understand concepts like SPI.

![TransmitterPhoto](./Photos/SensorPhoto.jpeg)

## Tools Used
KiCad was used to create the schematics which can be found in the Schematics subdirectory. 
Cpp was used for the embedded software with Cmake used for the more-complicated transmitter code. 

## Embedded Code
As I am a Software Engineer this was particularly interesting to me. The greatest complexity of the system comes from the utilisation of the NRF24L01 modules to transmit information OTA. This involved the use of the relevant datasheet to get register values, and a solid amount of SPI protocol learning for me. For the Transmitter I did not cheat and use the NRF library, as I wanted to learn as much as possible, but for the receiver I did :)

## Building
### Transmitter
To build the transmitter code use the cmakeRunner.sh provided in the SensorTransmitter subdirectory, in commandline using: <code>./cmakeRunner.sh</code>

### Receiver
To build the receiver code you can use the Arduino Ide, although I have provided a .ino which can be directly loaded onto the Arduino receiver module. 
