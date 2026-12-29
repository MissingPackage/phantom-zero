"""Render the embedded framebuffer on a desktop. Demo input only."""
import ctypes
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sim = ctypes.CDLL(str(ROOT / "build/sim.so"))
frame = (ctypes.c_ubyte * 1024)()
for func in (sim.reset, sim.step, sim.press, sim.render):
    func.restype = None
sim.reset()


def pixels():
    sim.render(frame)
    return bytes((frame[i >> 3] >> (i & 7)) & 1 for i in range(128 * 64))


def preview():
    from PIL import Image

    board = Image.new("RGB", (544, 356), "#171a1c")
    def tile(n):
        screen = Image.frombytes("P", (128, 64), pixels())
        screen.putpalette([255, 166, 56, 35, 23, 16])
        board.paste(screen.convert("RGB"), (7 + n % 4 * 134, 6 + n // 4 * 70))

    tile(0)
    sim.press(4)
    sim.press(0)
    sim.press(0)  # Places
    for tick in range(360):
        if tick == 240:
            sim.press(2)
        if tick == 315:
            sim.press(3)
        sim.step()
    sim.press(1)
    sim.press(1)  # Watch
    sim.press(3)
    for n in range(15):
        if n:
            sim.press(1)
        if n == 4:
            sim.press(2)  # IR, shared by Signal Dex and Rhythm
        if n == 10:
            for _ in range(28):
                sim.step()
        if n == 11:
            sim.press(2)
        tile(n + 1)
    sim.reset()
    sim.press(3)
    sim.press(4)
    tile(16)
    sim.press(4)
    for i in range(30):
        sim.step()
        if i == 9:
            tile(17)
    tile(18)
    sim.press(6)
    sim.press(3)
    sim.press(3)
    sim.press(4)
    tile(19)
    board.resize((1632, 1068), 0).save(ROOT / "docs/screens.png")


def desktop():
    import tkinter as tk

    window = tk.Tk()
    window.title("PHANTOM   /   SIMULATOR")
    window.configure(bg="#171a1c", padx=20, pady=20)
    display = tk.Label(window, bd=0)
    display.pack()
    tk.Label(window, bg="#171a1c", fg="#ffc175",
             text="Arrows   navigate      Enter   OK      R   hold OK      Esc   exit",
             pady=12).pack()
    keys = {"Left": 0, "Right": 1, "Up": 2, "Down": 3, "Return": 4, "r": 5, "BackSpace": 6}

    def key(event):
        if event.keysym == "Escape":
            window.destroy()
        elif event.keysym in keys:
            sim.press(keys[event.keysym])

    def redraw():
        sim.step()
        raw = bytes(pixels()).translate(bytes.maketrans(b"\x00\x01", b"\xff\x00"))
        data = b"P5\n128 64\n255\n" + raw
        image = tk.PhotoImage(data=data, format="PPM")
        display.image = image.zoom(5, 5)
        display.configure(image=display.image)
        window.after(90, redraw)

    window.bind("<KeyPress>", key)
    redraw()
    window.mainloop()


if __name__ == "__main__":
    if "--preview" in sys.argv:
        preview()
    else:
        desktop()
