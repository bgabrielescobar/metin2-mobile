"""Check the 1280x720 QA emulator screenshots for keyboard/title overlap."""
import argparse
import json
from pathlib import Path


def measure(folder):
    import numpy as np
    from PIL import Image
    def pixels(name):
        with Image.open(folder / name) as screen:
            if screen.size != (1280, 720):
                raise ValueError("Expected 1280x720 landscape QA captures")
            return np.asarray(screen.convert("RGB"), dtype=np.float32)
    idle = pixels("acceso-python.png")
    ime = pixels("teclado.png")
    # Compare the illustrated title and pair of input frames independently.
    # Avoid the animated embers at the edges and text inside the form.
    def track(x, y, w, h):
        patch = idle[y:y+h, x:x+w]
        if patch.std() < 25:
            raise ValueError("Missing login artwork or board")
        # The fixed vignette darkens the top of the screen as the logo moves.
        # Compare normalized patterns so the brightness change is not a shift.
        def normalize(region):
            return (region - region.mean()) / max(1.0, float(region.std()))
        template = normalize(patch)
        errors = [1.0 - float((template * normalize(ime[y-d:y-d+h, x:x+w])).mean())
                  for d in range(y+1)]
        return min(range(len(errors)), key=errors.__getitem__), min(errors)
    title, title_error = track(420, 105, 440, 112)
    board, board_error = track(520, 305, 240, 115)
    gap = (275-board) - (222-title)
    return dict(title_shift=title, board_shift=board, gap_px=gap,
                title_error=round(title_error,2), board_error=round(board_error,2),
                success=board>25 and abs(title-board)<=6 and gap>=25 and
                        title_error<0.35 and board_error<0.35)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    result = measure(parser.parse_args().folder)
    print(json.dumps(result))
    raise SystemExit(0 if result["success"] else 1)
