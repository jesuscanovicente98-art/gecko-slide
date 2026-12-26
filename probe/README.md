# Lector del panel (VUSION 2.6 BWRY, GU140)

Programa mínimo que se carga **en RAM** por SWD y no escribe en la flash. Lee el identificador y la OTP de la pantalla y deja el
resultado en `0x20007000`. Solo envía los comandos `70`, `A4` y `A1`: nunca enciende la alta tensión. No toca la flash externa, el NFC ni los LED.

**Sin probar en una etiqueta real.** Los pines de la pantalla (PC0-PC4, PC6) son los de las V300 de 5,9" y 7,4".

Todo se ejecuta en la Raspberry Pi, desde esta carpeta, con la etiqueta a 3,3 V y sin pilas.

1. Estado del bloqueo (no cambia nada, funciona con el chip bloqueado):

       sudo openocd -f openocd/tag.cfg -f openocd/status.cfg

   Si no responde, quita los 3,3 V de la etiqueta unos segundos, vuelve a darlos y repite. Bloqueado, a veces solo contesta a la primera conexión.

2. Con el chip **ya desbloqueado** (el desbloqueo borra el firmware original para siempre y no lo hace nada de esta carpeta):

       sudo openocd -f openocd/tag.cfg -f openocd/run_probe.cfg
       python3 decode.py result.bin

Compilar: `make GSDK=/ruta/a/gecko_sdk` (v4.4.1). Pruebas en el PC: `sh test/run.sh`.
