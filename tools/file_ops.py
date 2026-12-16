# SPDX-License-Identifier: MIT
"""File publication and locking shared by the journal and landing tools."""
from contextlib import contextmanager
import os
from pathlib import Path
from tempfile import NamedTemporaryFile


@contextmanager
def atomic_output(path, *, replace=False, **options):
    """Publish only closed, complete files. By default never replace a racing writer."""
    tmp = NamedTemporaryFile(dir=Path(path).parent, delete=False, **options)
    try:
        with tmp:
            yield tmp
        if replace:
            os.replace(tmp.name, path)
        elif os.name == "nt":
            # Windows rename fails if the destination appeared meanwhile.
            os.rename(tmp.name, path)
        else:
            os.link(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


@contextmanager
def table_lock(directory):
    """Serialize both writers, even while the table itself is being replaced."""
    if os.name == "nt":
        import msvcrt

        # Windows cannot open a directory as a regular descriptor. Lock byte
        # zero, even on an empty file. Keep the file so all waiters share it.
        with (Path(directory) / ".ra2-tables.lock").open("a+b") as lock:
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
            try:
                yield
            finally:
                msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
    else:
        import fcntl

        fd = os.open(directory, os.O_RDONLY)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX)
            yield
        finally:
            os.close(fd)
