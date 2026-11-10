"""Rigenera compile_commands.json dopo ogni build dell'ESP32 che ha ricompilato qualcosa.

clangd trova gli header (Arduino.h, le librerie in lib/) solo grazie a
compile_commands.json. PlatformIO aggiunge il percorso di una libreria solo
quando qualcuno la include, quindi dopo una libreria nuova il file resta
vecchio e l'editor dice "file non trovato" anche se il firmware compila.

Il target compiledb di PlatformIO funziona solo da riga di comando: lo
lanciamo come processo a parte, a build finita (atexit), così non si
sovrappone alla build in corso. Su una build che non ha cambiato niente non
parte, quindi non rallenta.
"""

import atexit
import subprocess

from SCons.Script import COMMAND_LINE_TARGETS, GetBuildFailures  # type: ignore

Import("env")  # type: ignore  # noqa: F821

_relinked = False


def _mark_relinked(target, source, env):
    global _relinked
    _relinked = True


def _refresh():
    if not _relinked or GetBuildFailures():
        return

    print("Aggiorno compile_commands.json per clangd...")
    subprocess.run(
        [
            env.subst("$PYTHONEXE"),
            "-m",
            "platformio",
            "run",
            "--silent",
            "--environment",
            env["PIOENV"],
            "--target",
            "compiledb",
            "--project-dir",
            env.subst("$PROJECT_DIR"),
        ],
        check=False,
    )


# Il processo lanciato qui sotto ha come target compiledb: senza questo
# controllo si richiamerebbe all'infinito.
if "compiledb" not in COMMAND_LINE_TARGETS and not env.IsIntegrationDump():
    env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf", _mark_relinked)
    atexit.register(_refresh)
