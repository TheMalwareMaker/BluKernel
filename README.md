# BluKernel

*[English version](README.en.md)*

Piccolo sistema operativo hobby per x86 (32 e 64 bit), scritto da zero in C e Assembly. È un progetto per imparare.

## Funzioni

- Menu GRUB per scegliere la versione a 32 o 64 bit
- Shell testuale con orologio
- Animazioni di avvio, riavvio e arresto
- Schermata blu in stile retro per i comandi sbagliati
- Suoni dallo speaker del PC
- File di una riga in memoria (si perdono allo spegnimento)
- Snake
- Desktop 320×200 con mouse, finestre e icone

## Comandi

| Comando | Cosa fa |
|---|---|
| `help` | elenca i comandi |
| `gui` | apre il desktop (`Esc` per uscire) |
| `snake` | gioca a Snake (frecce o WASD) |
| `ls` | elenca i file |
| `scrivi nome testo` | crea o sovrascrive un file |
| `leggi nome` | mostra un file |
| `cancella nome` | elimina un file |
| `beep` | suona una melodia |
| `ciao` | saluta |
| `ver` | mostra la versione |
| `clear` | pulisce lo schermo |
| `reboot` | riavvia |
| `shutdown` | spegne (in macchina virtuale) |

La tastiera usa il layout US.

## Compilare ed eseguire

Su Ubuntu o WSL:

```bash
sudo apt install build-essential nasm qemu-system-x86 grub-pc-bin grub-common xorriso mtools
make run
```

`make run` crea `blukernel.iso` e la avvia in QEMU. Serve l'avvio BIOS/Legacy: UEFI puro non è supportato.

## Struttura

| File | Contenuto |
|---|---|
| `boot.asm` | avvio a 32 bit |
| `boot64.asm` | passaggio alla modalità a 64 bit |
| `kernel.c` | kernel, shell, Snake e desktop |
| `linker.ld` | disposizione in memoria |
| `grub.cfg` | menu di avvio |
| `makefile` | compilazione |

## Avvertenze e crediti

Progetto sperimentale: provalo in una macchina virtuale.

Il codice è stato scritto in gran parte con l'assistenza dell'IA (Claude, di Anthropic).

La ISO usa il bootloader [GNU GRUB](https://www.gnu.org/software/grub/), distribuito con licenza GPLv3.
