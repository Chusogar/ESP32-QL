/*

ESP32-QL, a Sinclair QL emulator for Espressif ESP32 SoC

Built on the architecture and components of ESPectrum:
Copyright (c) 2023-2025 Víctor Iborra [Eremus] and 2023 David Crespo [dcrespo3d]
https://github.com/EremusOne/ESPectrum

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

*/

// The OSD's texts in English, Spanish and Portuguese (ESPectrum's three
// languages), the Spanish ones in code page 437, the Portuguese in 860 (the
// font's): \xA0 á, \x82 é, \xA1 í, \xA2 ó, \xA3 ú, \xA4 ñ, \xA8 ¿, \xAD ¡,
// \x84 ã, \x87 ç, \x88 ê, \x94 õ (860), \x83 â

#ifndef QL_MESSAGES_h
#define QL_MESSAGES_h

#include "fabgl.h"

#define NLANGS 3

// The OSD's title and bottom bars (65 columns: the 400-pixel window)
#define OSD_TITLE  " ESP32-QL  Sinclair QL emulator, ESPectrum's GUI                 "
#define ERROR_TITLE  "  !!!   ERROR - THE QL STOPPED   !!!                             "
#define ERROR_BOTTOM "  ESP32-QL: Ctrl+F12 restarts                                    "
#define OSD_BOTTOM " github.com/Chusogar/ESP32-QL     github.com/EremusOne/ESPectrum  "

static const int LANGCODEPAGE[NLANGS] = { 437, 437, 860 };

// ---------------------------------------------------------------------------
// Menus (the first line, the title)
// ---------------------------------------------------------------------------
static const char *MENU_MAIN[NLANGS] = {
    "Microdrives\t>\nDisks (WIN / FLP)\t>\nMachine\t>\nOptions\t>\nReset\t>\nHelp\nAbout\n",
    "Microdrives\t>\nDiscos (WIN / FLP)\t>\nM\xA0quina\t>\nOpciones\t>\nResetear\t>\nAyuda\nAcerca de\n",
    "Microdrives\t>\nDiscos (WIN / FLP)\t>\nM\xA0quina\t>\nOp\x87\x94" "es\t>\nReiniciar\t>\nAjuda\nSobre\n"
};

static const char *MENU_MDV_TITLE[NLANGS] = { "Microdrives\n", "Microdrives\n", "Microdrives\n" };
static const char *MENU_MDV_ACT1[NLANGS] = {
    "mdv1_\nInsert\nInsert and boot\nEject\n",
    "mdv1_\nInsertar\nInsertar y arrancar\nExpulsar\n",
    "mdv1_\nInserir\nInserir e iniciar\nEjetar\n"
};
static const char *MENU_MDV_ACT2[NLANGS] = {
    "mdv2_\nInsert\nEject\n",
    "mdv2_\nInsertar\nExpulsar\n",
    "mdv2_\nInserir\nEjetar\n"
};
static const char *MENU_DISK[NLANGS] = {
    "Disks (WIN / FLP)\nLoad an image\nEject\n",
    "Discos (WIN / FLP)\nCargar una imagen\nExpulsar\n",
    "Discos (WIN / FLP)\nCarregar uma imagem\nEjetar\n"
};
static const char *MENU_MACHINE[NLANGS] = {
    "Machine\nRAM\t>\nSystem ROM\t>\nStart-up\t>\nAuto-boot\t>\n",
    "M\xA0quina\nRAM\t>\nROM del sistema\t>\nArranque\t>\nAuto-arranque\t>\n",
    "M\xA0quina\nRAM\t>\nROM do sistema\t>\nIn\xA1" "cio\t>\nAuto-in\xA1" "cio\t>\n"
};
static const char *MENU_RAM[NLANGS] = {
    "RAM\n128 KB\t[0]\n640 KB\t[1]\n896 KB\t[2]\n",
    "RAM\n128 KB\t[0]\n640 KB\t[1]\n896 KB\t[2]\n",
    "RAM\n128 KB\t[0]\n640 KB\t[1]\n896 KB\t[2]\n"
};
static const char *MENU_ROM[NLANGS] = {
    "System ROM\nAuto: ql.zip / js.rom\t[A]\nA .rom on the SD card\t[F]\n",
    "ROM del sistema\nAuto: ql.zip / js.rom\t[A]\nUna .rom de la SD\t[F]\n",
    "ROM do sistema\nAuto: ql.zip / js.rom\t[A]\nUma .rom do cart\x84o SD\t[F]\n"
};
static const char *MENU_BOOT[NLANGS] = {
    "Start-up\nF1 Monitor\t[0]\nF2 TV\t[1]\nAsk (the QL's prompt)\t[2]\n",
    "Arranque\nF1 Monitor\t[0]\nF2 TV\t[1]\nPreguntar (el del QL)\t[2]\n",
    "In\xA1" "cio\nF1 Monitor\t[0]\nF2 TV\t[1]\nPerguntar (o do QL)\t[2]\n"
};
static const char *MENU_YESNO[NLANGS] = {
    "Yes\t[Y]\nNo\t[N]\n",
    "S\xA1\t[Y]\nNo\t[N]\n",
    "Sim\t[Y]\nN\x84o\t[N]\n"
};
static const char *MENU_AUTOBOOT_TITLE[NLANGS] = { "Auto-boot\n", "Auto-arranque\n", "Auto-in\xA1" "cio\n" };
static const char *MENU_OPTIONS[NLANGS] = {
    "Options\nLanguage\t>\nVolume\t>\nPS/2 keyboard port\t>\nScanlines\t>\nScreen position\t>\nStats on screen\t>\n",
    "Opciones\nIdioma\t>\nVolumen\t>\nPuerto del teclado PS/2\t>\nScanlines\t>\nPosici\xA2n de la imagen\t>\nEstad\xA1sticas en pantalla\t>\n",
    "Op\x87\x94" "es\nIdioma\t>\nVolume\t>\nPorta do teclado PS/2\t>\nScanlines\t>\nPosi\x87\x84o da imagem\t>\nEstat\xA1sticas na tela\t>\n"
};
static const char *MENU_LANG[NLANGS] = {
    "Language\nEnglish\t[0]\nEspa\xA4ol\t[1]\nPortugu\x88s\t[2]\n",
    "Idioma\nEnglish\t[0]\nEspa\xA4ol\t[1]\nPortugu\x88s\t[2]\n",
    "Idioma\nEnglish\t[0]\nEspa\xA4ol\t[1]\nPortugu\x88s\t[2]\n"
};
static const char *MENU_VOLUME[NLANGS] = {
    "Volume\nMute\t[0]\nLow\t[4]\nMedium\t[8]\nHigh\t[12]\nMaximum\t[16]\n",
    "Volumen\nSilencio\t[0]\nBajo\t[4]\nMedio\t[8]\nAlto\t[12]\nM\xA0ximo\t[16]\n",
    "Volume\nMudo\t[0]\nBaixo\t[4]\nM\x82" "dio\t[8]\nAlto\t[12]\nM\xA0ximo\t[16]\n"
};
static const char *MENU_PS2PORT[NLANGS] = {
    "PS/2 keyboard port\nAuto\t[0]\nKeyboard connector\t[1]\nMouse connector\t[2]\n",
    "Puerto del teclado PS/2\nAuto\t[0]\nConector del teclado\t[1]\nConector del rat\xA2n\t[2]\n",
    "Porta do teclado PS/2\nAuto\t[0]\nConector do teclado\t[1]\nConector do mouse\t[2]\n"
};
static const char *MENU_SCANLINES_TITLE[NLANGS] = { "Scanlines\n", "Scanlines\n", "Scanlines\n" };
static const char *MENU_STATS_TITLE[NLANGS] = { "Stats on screen\n", "Estad\xA1sticas en pantalla\n", "Estat\xA1sticas na tela\n" };
static const char *MENU_CENTER[NLANGS] = {
    "Screen position\nLeft\nRight\nUp\nDown\nCentre\n",
    "Posici\xA2n de la imagen\nIzquierda\nDerecha\nArriba\nAbajo\nCentrar\n",
    "Posi\x87\x84o da imagem\nEsquerda\nDireita\nAcima\nAbaixo\nCentralizar\n"
};
static const char *MENU_RESET[NLANGS] = {
    "Reset\nSoft reset (the QL)\nHard reset (the QL, its media out)\nESP32 reset\n",
    "Resetear\nReset suave (el QL)\nReset completo (el QL, sin medios)\nReset del ESP32\n",
    "Reiniciar\nReset suave (o QL)\nReset completo (o QL, sem m\xA1" "dias)\nReset do ESP32\n"
};

// File dialogs' titles
static const char *MENU_MDV_SEL[NLANGS] = { "Microdrive cartridge", "Cartucho de microdrive", "Cartucho de microdrive" };
static const char *MENU_DSK_SEL[NLANGS] = { "WIN / FLP image", "Imagen WIN / FLP", "Imagem WIN / FLP" };
static const char *MENU_ROM_SEL[NLANGS] = { "QL system ROM (48 KB)", "ROM del sistema del QL (48 KB)", "ROM do sistema do QL (48 KB)" };

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------
static const char *OSD_NONE[NLANGS] = { "(empty)", "(vac\xA1o)", "(vazio)" };
static const char *OSD_MDV_IN[NLANGS] = { "Cartridge inserted", "Cartucho insertado", "Cartucho inserido" };
static const char *OSD_MDV_OUT[NLANGS] = { "Cartridge ejected", "Cartucho expulsado", "Cartucho ejetado" };
static const char *OSD_MDV_BAD[NLANGS] = { "Not a QLAY .mdv (174930 bytes)", "No es un .mdv QLAY (174930 bytes)", "N\x84o \x82 um .mdv QLAY (174930 bytes)" };
static const char *OSD_DSK_IN[NLANGS] = { "Disk image mounted", "Imagen de disco montada", "Imagem de disco montada" };
static const char *OSD_DSK_OUT[NLANGS] = { "Disk image ejected", "Imagen de disco expulsada", "Imagem de disco ejetada" };
static const char *OSD_DSK_BAD[NLANGS] = { "Not a QXL.WIN or QL floppy image", "No es un QXL.WIN ni un disquete del QL", "N\x84o \x82 um QXL.WIN nem um disquete do QL" };
static const char *OSD_NOSD[NLANGS] = { "No SD card", "No hay tarjeta SD", "Sem cart\x84o SD" };
static const char *OSD_RESTART[NLANGS] = { "Restart to apply", "Reiniciar para aplicar", "Reiniciar para aplicar" };
static const char *OSD_RESTART_NOW[NLANGS] = { "Restart the ESP32 now?", "\xA8" "Reiniciar el ESP32 ahora?", "Reiniciar o ESP32 agora?" };
static const char *OSD_RESET_DONE[NLANGS] = { "QL reset", "QL reseteado", "QL reiniciado" };
static const char *OSD_VOLUME[NLANGS] = { "Volume", "Volumen", "Volume" };
static const char *OSD_PAUSE[NLANGS] = { "--=[ PAUSED ]=--", "--=[ PAUSADO ]=--", "--=[ PAUSA ]=--" };
static const char *OSD_SCREENSHOT[NLANGS] = { "Screenshot saved", "Captura guardada", "Captura salva" };
static const char *OSD_ROM_OK[NLANGS] = { "ROM loaded", "ROM cargada", "ROM carregada" };
static const char *OSD_ROMS_MISSING_TITLE[NLANGS] = { "No QL ROMs", "Faltan las ROMs del QL", "Faltam as ROMs do QL" };
static const char *OSD_ROMS_MISSING[NLANGS] = {
    "Put MAME's ql.zip, or js.rom and\nipc.rom, in /ql on the SD card,\nor choose a ROM: F12, Machine.",
    "Pon el ql.zip de MAME, o js.rom e\nipc.rom, en /ql de la tarjeta SD,\no elige una ROM: F12, M\xA0quina.",
    "Coloque o ql.zip do MAME, ou js.rom\ne ipc.rom, em /ql do cart\x84o SD,\nou escolha uma ROM: F12, M\xA0quina."
};

static const char *OSD_ANYKEY[NLANGS] = { "Any key: back", "Cualquier tecla: volver", "Qualquer tecla: voltar" };

// The help (F12, Help)
static const char *OSD_HELP_TITLE[NLANGS] = { "Keys", "Teclas", "Teclas" };
static const char *OSD_HELP[NLANGS] = {
    " F1-F5       the QL's F1-F5\n"
    " F6 / F7     mdv1_ / mdv2_ cartridge\n"
    " F8          WIN / FLP disk image\n"
    " F9 / F10    volume down / up\n"
    " F11         reset the QL\n"
    " F12         menu\n"
    " Ctrl+F12    reset the ESP32\n"
    " Print Scr   screenshot (/ql/shots)\n"
    " Pause       pause\n"
    " Backspace   CTRL+LEFT (delete)\n"
    " Delete      CTRL+RIGHT\n"
    " Home / End  ALT+LEFT / ALT+RIGHT\n"
    " ` ~         the QL's pound key\n",
    " F1-F5       F1-F5 del QL\n"
    " F6 / F7     cartucho de mdv1_ / mdv2_\n"
    " F8          imagen de disco WIN / FLP\n"
    " F9 / F10    bajar / subir volumen\n"
    " F11         resetear el QL\n"
    " F12         men\xA3\n"
    " Ctrl+F12    resetear el ESP32\n"
    " Impr Pant   captura (/ql/shots)\n"
    " Pausa       pausa\n"
    " Retroceso   CTRL+IZQUIERDA (borrar)\n"
    " Supr        CTRL+DERECHA\n"
    " Inicio/Fin  ALT+IZQUIERDA / DERECHA\n"
    " ` ~         la tecla de la libra del QL\n",
    " F1-F5       F1-F5 do QL\n"
    " F6 / F7     cartucho do mdv1_ / mdv2_\n"
    " F8          imagem de disco WIN / FLP\n"
    " F9 / F10    diminuir / aumentar volume\n"
    " F11         reiniciar o QL\n"
    " F12         menu\n"
    " Ctrl+F12    reiniciar o ESP32\n"
    " Print Scr   captura (/ql/shots)\n"
    " Pause       pausa\n"
    " Backspace   CTRL+ESQUERDA (apagar)\n"
    " Delete      CTRL+DIREITA\n"
    " Home / End  ALT+ESQUERDA / DIREITA\n"
    " ` ~         a tecla da libra do QL\n"
};

// ---------------------------------------------------------------------------
// ESPectrum's file dialog and dialogs (their texts)
// ---------------------------------------------------------------------------
static const char *ERR_FS_EXT_FAIL[NLANGS] = { "Cannot mount external storage!", "\xAD" "Almacenamiento externo no disponible!", "\xAD" "Armazenamento externo n\x84o dispon\xA1vel!" };
static const char *FILE_DLG_NEW[NLANGS] = { "&New" , "&Nuevo" , "&Novo"};
static const char *FILE_DLG_MKDIR[NLANGS] = { "&Mkdir" , "&Mkdir" , "&Mkdir"};
static const char *FILE_DLG_FIND[NLANGS] = { "&Find" , "B&\xA3sq." , "&Proc."};
static const char *FILE_DLG_RENAME[NLANGS] = { "&Rename" , "&Ren." , "&Ren."};
static const char *FILE_DLG_DELETE[NLANGS] = { "&Delete" , "&Borrar" , "&Del."};
static const char *FILE_DLG_INPUT[NLANGS] = { "Name: " , "Nomb: " , "Nome: "};
static const char *FILE_DLG_FINDPROMPT[NLANGS] = { "&Find: " , "B&\xA3sq: " , "&Proc: "};
static const fabgl::VirtualKey FileDlgKeys[NLANGS][10] = {
    {fabgl::VK_N, fabgl::VK_n, fabgl::VK_M, fabgl::VK_m, fabgl::VK_F, fabgl::VK_f, fabgl::VK_R, fabgl::VK_r, fabgl::VK_D, fabgl::VK_d},
    {fabgl::VK_N, fabgl::VK_n, fabgl::VK_M, fabgl::VK_m, fabgl::VK_U, fabgl::VK_u, fabgl::VK_R, fabgl::VK_r, fabgl::VK_B, fabgl::VK_b},
    {fabgl::VK_N, fabgl::VK_n, fabgl::VK_M, fabgl::VK_m, fabgl::VK_P, fabgl::VK_p, fabgl::VK_R, fabgl::VK_r, fabgl::VK_D, fabgl::VK_d}
};
static const char *MENU_DELETE_CURRENT_DIR[NLANGS] = { "Delete directory", "Borrar directorio", "Excluir diret\xA2rio" };
static const char *MENU_DELETE_CURRENT_FILE[NLANGS] = { "Delete file", "Borrar archivo", "Excluir arquivo" };
static const char *OSD_DIREXISTS_WARN[NLANGS] = { "Directory exists", "El directorio ya existe", "Diret\xA2rio existe" };
static const char *OSD_DIRNOTEMPTY_WARN[NLANGS] = { "Directory not empty", "Directorio no vacio", "Diret\xA2rio n\x84o est\xA0 vazio" };
static const char *OSD_DLG_SURE[NLANGS] = { "Are you sure?", "\xA8" "Desea continuar?", "Quer continuar?" };
static const char *OSD_FILEERROR_WARN[NLANGS] = { "File error: ", "Error de archivo: ", "Erro de arquivo: " };
static const char *OSD_FILEEXISTS_WARN[NLANGS] = { "File exists", "El archivo ya existe", "Arquivo existe" };
static const char *OSD_FILE_INDEXING[NLANGS] = { "Indexing", "Indexando", "Indexa\x87\x84o" };
static const char *OSD_FILE_INDEXING_1[NLANGS] = { "  Sorting   ", "   Ordenando   ", "   Ordena\x87\x84o   " };
static const char *OSD_FILE_INDEXING_3[NLANGS] = { "  Cleaning  ", "   Limpiando   ", "   Limpando    " };
static const char *OSD_READONLY_FILE_WARN[NLANGS] = { "Read only file", "Archivo de solo lectura", "Arquivo de somente leitura" };
static const char *OSD_FAT32_INVALIDCHAR[NLANGS] = { "FAT32 invalid character", "Car\xA0" "cter no v\xA0lido en FAT32", "Caractere inv\xA0lido em FAT32" };
static const char *OSD_MSGDIALOG_YESNO[NLANGS] = { " Yes  \n  No  \n", "  S\xA1  \n  No  \n", " Sim  \n N\x84o  \n" };

#endif
