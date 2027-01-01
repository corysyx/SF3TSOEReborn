"""What the game's program file is called, for every script. CMakeLists.txt has the same name as OUTPUT_NAME.

Only the file's name is new. The name that the toolkit is given stays "sf3tsoereborn" (src/sf3tsoereborn_app.h), so the
settings (sf3tsoereborn.toml), the logs and everything saved stay where they are.
"""
import os

GAME = "USF3-Online"
OLD_GAME = "sf3tsoereborn"  # what it was called until January 2027


def file_name(name, windows):
    return name + ".exe" if windows else name


def tidy_old_game(root, windows):
    """Takes the program with the old name out of the game's folder, so that nobody starts an old version by mistake.

    Only when the new one is there. Returns False when the old one can't be taken away now (it is still running).
    """
    old, new = os.path.join(root, file_name(OLD_GAME, windows)), os.path.join(root, file_name(GAME, windows))
    if not os.path.isfile(old):
        return True
    if not os.path.isfile(new):
        return False
    try:
        os.remove(old)
    except OSError:
        return False
    return True
