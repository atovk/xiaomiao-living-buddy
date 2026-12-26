# Screens on the computer

`render_screens.cpp` puts the console into every state worth looking at and draws it with the real renderer;
`stubs/` stands in for the few Arduino headers Adafruit GFX asks for. Build and run it with `python3 tools/preview.py`.

A new screen or state needs one more `shot("name", ...)` line here, and then
`UPDATE_SCREENS=1 python3 -m unittest discover -s tests` to approve it.
