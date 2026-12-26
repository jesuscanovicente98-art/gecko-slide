# Proyecto: firmware propio para una etiqueta SES-imagotag VUSION 2.6 BWRY GU140

Responde en español. El usuario trabaja en Windows y llega a una Raspberry Pi 3 por SSH.

## Objetivo
Adaptar SESoid / Gecko Slide (https://github.com/steanlab/SESoid, GPL v3) a esta etiqueta:
enviarle imágenes por Bluetooth LE desde una web y actualizar el firmware por Bluetooth (OTA).

- Rama de trabajo: `etiqueta-2.6-bwry` del fork. No tocar `main` ni abrir pull requests al proyecto original.
- Alcance actual: solo la pantalla, sus pruebas y el lector mínimo (`probe/`). La web queda para después.

## Reglas de seguridad (hardware)
- NO borrar ni desbloquear el chip sin que el usuario lo confirme en ese momento. Se pierde el firmware original para siempre.
- Solo 3,3 V en la etiqueta. Nunca 5 V (pines 2 y 4 de la Pi). Sin pilas mientras esté conectada.
- Desenchufar la Pi antes de tocar cables. Nada de pilas de litio sueltas en los montajes: ya hubo un incendio.
- No grabar binarios hechos para otras etiquetas (SESoid 5,9", OEPL 7,4", Solum).
- No grabar todavía el firmware completo de esta rama: primero el lector mínimo. No activar nada en `ble_board.h` sin haber comprobado sus pines.
- Orden: leer el estado; después el lector mínimo o un LED; después la pantalla; la radio al final.

## Estado (26-12-2026)
Código (probado solo con simulaciones en el PC, nada en la etiqueta):
- [x] `ble_panel.c` adaptado al E2266QS0F9, con pruebas de secuencia, imagen y fallos
- [x] Tamaños de imagen y de espacios en la flash externa; imagen de arranque de 296 x 152
- [x] `probe/`: lector mínimo en RAM y configuración de OpenOCD
- [ ] Web (`docs/`) y sus pruebas: siguen siendo las de 5,9". No sirven con este firmware
- [x] `firmware/inc/ble_board.h`: flash externa, NFC y alta tensión desactivados en el firmware completo hasta comprobar los pines

Hardware:
- [ ] Raspberry Pi OS 64-bit en la Pi 3: grabándose la tarjeta
- [ ] OpenOCD compilado en la Pi (`--enable-linuxgpiod`); falta la salida de `openocd --version` y `gpiodetect`
- [ ] Puntos SWD comprobados con continuidad: PENDIENTE
- [ ] Polaridad de las pinzas de las pilas: PENDIENTE
- [ ] Estado del bloqueo leído (`probe/openocd/status.cfg`)
- [ ] Desbloqueo
- [ ] Identificador y OTP leídos (`probe/openocd/run_probe.cfg`)

## Hardware
- MCU: EFR32FG22 C121, QFN40. RAM 32 KB. Flash: probablemente 256 KB, SIN CONFIRMAR (el lector muestra MSIZE; en la de 7,4" son 256 KB).
- Panel: probable Pervasive E2266QS0F9 (SIN CONFIRMAR: buscar `SE2266QS0F9` detrás de la pantalla).
- NFC: hay antena en la placa. Flash SPI externa: SIN CONFIRMAR.
- LED: dos en el borde junto a la antena, uno blanco/amarillo y otro que parece RGB (vistos en las fotos).

### Programación (SWD). Puntos deducidos de fotos, SIN MEDIR
| Señal | Patilla QFN40 | Punto en la placa | Raspberry Pi 3 |
|---|---|---|---|
| RESETn | 11 | 2 | pin 16 (GPIO23) |
| SWCLK (PA01) | 22 | 4 | pin 22 (GPIO25) |
| SWDIO (PA02) | 23 | 9 (si no, el 6) | pin 18 (GPIO24) |
| 3,3 V | - | pinza + de las pilas | pin 1 |
| GND | - | pinza - de las pilas | pin 6 |

La numeración de los puntos está en `esquema-etiqueta-raspberry-pi-3.jpg` (la tiene el usuario; no está en el repositorio).

### Pines probables, SIN COMPROBAR en esta placa
Vienen de las V300 de 5,9" y 7,4".
- Pantalla: SDA PC0 (bidireccional), SCLK PC1, CS PC2, DC PC3, RST PC4, alimentación PC6 (bajo = encendida), BUSY PA7.
  En la etiqueta de 2,06" BUSY es PA8, que SESoid usa para detectar el NFC. El lector vigila las dos.
- Flash SPI: CLK PA0, MOSI PB0, MISO PA4, CS PA5, alimentación PA6 (bajo = encendida). SESoid no maneja PA6.
- NFC: PD2 / PD3, alimentado desde PC5.
- LED: PB1 verde, PB2 rojo, PB3 azul, PB4 blanco. Solo lucen si PC7 conmuta a 1-10 kHz.

## Panel E2266QS0F9
Referencia: https://github.com/DocBigs-Lab/ses-imagotag-bwr-epaper (`src/Epd266Y.cpp`, `doc/panel-2.66-zoll-bwry.md`), probada en una GL440.
- 296 líneas de 152 píxeles, 2 bits por píxel, 38 bytes por línea, 11.248 bytes en total.
- Colores: 0 negro, 1 blanco, 2 amarillo, 3 rojo. Primer píxel en los bits altos.
- Apaisado con el cable a la derecha: línea = x, píxel = 151 - y.
- BUSY: bajo = ocupado. Tras el reset sube ~1 ms, baja y sube de verdad a los ~50 ms: hay que exigir 50 ms seguidos en alto.
- Identificador (0x70): 83 02 01.
- OTP: reset, 0x70 y leer 2 bytes, 0xA4 con 15 00 01, esperar BUSY, 0xA1, 1 byte de relleno y 48 bytes, cada uno con su pulso de CS.
  El primero debe ser A5 y los bytes 19-22 deben ser 00 98 01 28. Si no, NO encender la alta tensión.
- El reloj debe volver a bajo antes de subir CS; si no, los bytes leídos salen desplazados.
- La secuencia de arranque, imagen y apagado está en `firmware/src/ble_panel.c`. Apagado: solo `02 00`, sin los `EE`/`FF` de la de 5,9".

## Decisiones en el código
- Las líneas se leen de la flash de 38 en 38 bytes, aunque crucen páginas.
- Espacios de la flash externa: 0x3000 bytes cada uno, registro en 0x2C00.
- Temperatura: valor fijo o sensor del chip, limitada a 0-50 °C. No se lee la del panel (sin comprobar).
- `BOARD_PANEL_HV 0`: cada actualización lee identificador y OTP y termina con el error 13 (panel reconocido, alta tensión desactivada).
- `BOARD_HAS_FLASH 0`: sin imágenes; los ajustes se pierden al reiniciar y la dirección y el nombre Bluetooth cambian en cada arranque.
  Si la placa no lleva flash, habrá que guardar ajustes, clave de identidad e imagen en otro sitio.
- `BOARD_HAS_NFC 0`: sin toques. La OTA y el reinicio, que SESoid autoriza con un toque, se permiten 180 s tras dar corriente o usar RESETn.
  Pasado ese tiempo la etiqueta deja de anunciarse por Bluetooth hasta volver a darle corriente.

## Compilación y pruebas
- Pruebas en el PC: `sh tests/host/build_panel_test.sh` (y las demás `build_*_test.sh`), `sh probe/test/run.sh`.
- GitHub Actions (`build.yml`): el artefacto `probe-gu140` es el único para la etiqueta. El firmware completo solo se compila como comprobación.
- El lector solo necesita `arm-none-eabi-gcc` y las cabeceras de Gecko SDK 4.4.1.

## OTA de SESoid
Dos espacios de 112 KB con intercambio y vuelta atrás. El firmware nuevo se da por bueno a los 5 s de arrancar,
así que si arranca con el Bluetooth roto hay que recuperar por SWD. El autor lo marca como nuevo y por verificar.
La primera carga siempre es por cable, con el binario `full` en la dirección 0 (la aplicación sola está enlazada para 0x6000).

## Desbloqueo
- Leer el estado con la Pi: `probe/openocd/status.cfg` (solo lectura, mismo protocolo que `tools/v300_unlock.py`, que necesita una sonda CMSIS-DAP).
- Incidencia https://github.com/OpenEPaperLink/Tag_FW_EFR32xG22/issues/27 (Pi 3, chip BG22): sirve para cableado y OpenOCD, pero NO usar su script de
  desbloqueo: escribe la orden en el registro de dirección (0x04) y no en el de datos (0x0C), y no coincide con `v300_unlock.py`.
- Con el chip bloqueado, a veces solo responde a la primera conexión tras darle corriente: quitar y volver a dar alimentación entre intentos.
  En la de 7,4" funcionó con nRESET conectado y alimentación desde la sonda, sin pilas.
- Tras desbloquear, copiar UserData (0x0FE00000) antes de nada.
- Etiqueta de 7,4" con el mismo chip: https://github.com/TenOfNine/imagotag-vusion-esl-reverse-engineering/issues/2
