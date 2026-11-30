"""Render a verified Linux job's terminal output as an animated README demo."""

import argparse
import re
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def actual_messages(log):
    expected = (
        "Starting the game server...",
        "Connecting to the game server...",
        "Connected with character: A",
        "Disconnected from the server.",
    )
    cursor = 0
    for message in expected:
        match = re.search(re.escape(message), log[cursor:])
        if match is None:
            raise ValueError(f"Missing terminal message: {message}")
        cursor += match.end()
        yield message


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--font", type=Path, required=True)
    args = parser.parse_args()
    dest = Path(__file__).resolve().parent
    commands = list(actual_messages(args.log.read_text(encoding="utf-8", errors="replace")))
    font = ImageFont.truetype(str(args.font), 23)
    small = ImageFont.truetype(str(args.font), 17)
    frames = []
    for limit in range(1, len(commands) + 1):
        frame = Image.new("RGB", (820, 350), "#101a27")
        draw = ImageDraw.Draw(frame)
        draw.rectangle((0, 0, 820, 49), fill="#223349")
        draw.text((24, 14), "Linux terminal  |  Systems Programming demo", fill="#e8eef5", font=small)
        draw.text((28, 74), "$ ./game-server/game-server", font=font, fill="#8ed7d0")
        draw.text((28, 111), commands[0], font=font, fill="#edf1f6")
        if limit > 1:
            draw.text((28, 160), "$ ./astronaut-client/astronaut-client", font=font, fill="#8ed7d0")
        for number, line in enumerate(commands[1:limit]):
            draw.text((28, 200 + 34 * number), line, font=font, fill="#edf1f6")
        draw.text((28, 315), "Rendered from actual client/server CI output", font=small, fill="#a6b5c7")
        frames.append(frame)
    frames[0].save(dest / "terminal-demo.gif", save_all=True, append_images=frames[1:],
                   duration=[1000, 780, 1150, 2500], loop=0, optimize=True)
    (dest / "terminal-demo.txt").write_text("\n".join(commands) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
