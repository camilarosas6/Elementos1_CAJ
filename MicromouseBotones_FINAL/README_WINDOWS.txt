MICROMOUSE - VS Code en Windows (Pico 2 W)

1. Instala VS Code y la extension "Raspberry Pi Pico" (acepta instalar las extensiones recomendadas).
2. En la extension, instala/verifica: Pico SDK 2.3.1, toolchain 13_2_Rel1 y picotool 2.3.1
   (quedan en C:\Users\<usuario>\.pico-sdk). Si usas otras versiones, ajusta las rutas en
   build_win.ps1 y .vscode\settings.json.
3. File > Open Folder... y abre esta carpeta.
4. Compilar: Ctrl+Shift+B (tarea "Compile Project"). Si la ruta del proyecto es muy larga o tiene
   caracteres raros, muevela a algo como C:\Micromouse.
5. Cargar: manten BOOTSEL al conectar la Pico por USB y copia build\SE1_EQ3_EQ4_PROYECTO_FINAL.uf2
   al disco RPI-RP2/RP2350. (Con la Pico ya en modo BOOTSEL tambien funciona la tarea "Run Project".)
6. Si PowerShell bloquea scripts, la tarea ya usa -ExecutionPolicy Bypass; no hace falta cambiar nada.

Placa: pico2_w. GP21 inicio, GP22 paro.
