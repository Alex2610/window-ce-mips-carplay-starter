# Getting a picture on the screen

CarPlay's video arrives as H.264. Two problems: decode it, and put the pixels on the screen fast enough. On a slow unit the second problem is as hard as the first.

## Decoding

- Your unit may have a **hardware H.264 decoder**. Try it first if you can find how to drive it (a DirectShow filter, an OpenMAX component, or a vendor API — look in the display/media driver DLLs). It will be far faster than software.
- **But it may not handle the stream.** CarPlay dongles send High profile with the 8×8 transform. The unit this project was built on had a hardware decoder that refused exactly that (it handled the simpler Main-profile streams fine). That is why this repository carries its own decoder.
- **The software decoder** is in `decoder/`: plain C with hand-written MIPS inner loops, bit-exact against ffmpeg (`decoder/test.sh` proves it on your computer). It needs a MIPS32 processor. It handles what a dongle sends: up to 800 wide, no B-pictures, CABAC, one slice per picture. `samples/play264` runs it on the unit and reports the time per picture and a checksum you can compare against the computer.

## Putting pixels up

Two routes, slow-and-universal versus fast-and-specific:

### GDI (works everywhere, slow)
Create a `DIBSection` in 16-bit colour, write your pixels into it, `BitBlt` it to the window's DC. `samples/play264` does this. It is simple and portable and it is the right way to get a first picture on screen. On a slow unit it will not keep up with full-rate video, but it proves the whole chain works.

### A hardware layer and scaler (fast, you must find it)
Most of these units have a display controller with several **layers** (the map, the UI, a video overlay) and a **scaler** that converts colour and resizes without using the main processor. Driving it is much faster. To find it:

- Look in the unit's display/video driver DLLs for layer and overlay controls (names like "SetLayer", "ShowOverlay", "VideoSize", "ChromaKey", "Scaler").
- These are often reached with `ExtEscape` on a device context (a private escape code), or through a stream driver.
- A common pattern is a **key colour**: you paint your window a specific colour, and the hardware shows the video layer wherever that colour is. You have to switch the right layer on and set the key, which the UI's own video playback does — so reading how the factory shows the reversing camera or a video file is the way to learn it.

On the unit this project targeted, using the scaler for colour conversion and a layer for the picture was the difference between stuttering and smooth. The exact calls were specific to that display driver and are not reproduced here; the method is to read your own driver.

## Colour

A dongle's stream is full-range YCbCr with the BT.601 matrix. `decoder/yuv565.c` converts that to 16-bit screen colour. Ordinary video files are usually limited-range and will look a little washed out through that path; that is expected, the dongle is the target.

## The layer trap that cost a whole car trip

If your picture does not appear even though decoding succeeds, suspect the **layer order**, not the decode: the video layer may be switched off, or the UI/desktop may be painted on top. And never touch the layer the reversing camera uses — the camera must always win.
