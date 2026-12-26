# Linux history and timing checks

The Debian 12 arm64 GCC 12.2 Release probe uses the pinned JUCE 7.0.12 and Xvfb. Install a usable font family for JUCE. The minimal container initially had no fonts and produced blank text. The measurements below use fonts-dejavu-core and JUCE_FONT_PATH=/usr/share/fonts/truetype/dejavu.

From the repository root, build the opt-in native target as described in [the native report](README.md). Run these commands in the same environment.

```sh
export JUCE_FONT_PATH=/usr/share/fonts/truetype/dejavu
cmake --build build/strict --target ShowMIDINative -j2
xvfb-run -a build/strict/ShowMIDINative --sustained
xvfb-run -a build/strict/ShowMIDINative --timing
xvfb-run -a build/strict/ShowMIDINative --graph-timing 2
xvfb-run -a build/strict/ShowMIDINative --reuse-graph 2
xvfb-run -a build/strict/ShowMIDINative --graphs /tmp/showmidi-graphs-1 1
xvfb-run -a build/strict/ShowMIDINative --graphs /tmp/showmidi-graphs-2 2
```

## History

The model receives 131,072 CC updates across 128 rows with timestamps advanced by 50 ms per tick. The 51.2 seconds are simulated. Pause at tick 255 and resume at 511. No painting occurs during the burst. Each row reaches 512 samples and retains the latest value. Resident memory was 6,148 KiB initially and 8,268 KiB at ticks 255, 511, 767 and 1,023. The 65,536 slots contain 1,048,576 bytes of sample payload. Allocator and paused-copy overhead are included in RSS.

Before the reset fix, all 65,536 slots remained allocated after reset. Reset now releases each history vector on the message thread. The rerun retained zero slots and reported 6,868 KiB RSS after reset and 6,120 KiB after destroying the state. RSS depends on allocator behaviour. The test exercises the reset path used by device removal. Physical removal remains unverified here.

## Rendering and latency

Component snapshots use 12 real-time CC and bend updates at 55 ms intervals. Bar and graph captures at forced scales [1× bar](linux/bar-1x.png), [1× graph](linux/graph-1x.png), [2× bar](linux/bar-2x.png), and [2× graph](linux/graph-2x.png) include the full component height. The fixture enlarges the component to at least 800 pixels for capture. These are offscreen JUCE snapshots.

Ten alternating-process runs of the default bar fixture at 1× showed p95 drain plus snapshot of 0.248–0.338 ms. Maximums of 5.18–5.72 ms occurred at frame zero. Snapshot thread CPU was 5.10–5.64 ms. The earlier 4.586 ms frame at index 686 did not recur in this fixture.

Graph mode at 2× showed later CPU-heavy snapshots in three paired runs. For example, frame 44 took 116.87 ms wall, with 116.86 ms of snapshot thread CPU. The reused-image variant also showed later spikes, including 60.25 ms wall at frame 564. Occasional drain wall stalls occurred separately. The synthetic synchronous snapshot loop is unlike a host's asynchronous repaint scheduling. A temporary SIGPROF stack sampler found JUCE software fills, FreeType glyph and kerning work, and font construction among sampled stacks. The sampler did not establish the cause of the rare extremes. Linux perf events were denied by container permissions. Real host latency remains unverified.

The timing probe reports per-frame wall and snapshot thread CPU for frames at or above 1 ms. Reused-image mode clears and repaints an existing image. Each run also checks unchanged MIDI bytes and 100 editor teardown cycles. Recheck after layout or font changes and on native Linux hardware.

## Integrated raster and memory checks

With the logical desktop fix, use explicit snapshot rasterisation. In one Xvfb session with Openbox running, repeat each of `--timing`, `--graph-timing` and `--reuse-graph` three times with arguments 1 and 2. The table shows median run p95 and worst maximum for drain plus snapshot, in milliseconds. Each run covers 1,000 frames and 160,000 input events. The previous comparison uses the source at `90ef210` and the revised painter is `46aa2fb`. It creates fonts once per paint and skips text and graph work outside the graphics clip.

| Raster / mode | Previous p95 / max | Revised p95 / max |
|---|---|---|
| 1× bar | 0.347 / 5.777 | 0.254 / 5.718 |
| 1× graph | 0.265 / 6.784 | 0.252 / 5.419 |
| 1× reused graph | 0.280 / 5.319 | 0.359 / 10.006 |
| 2× bar | 0.887 / 7.844 | 0.490 / 6.086 |
| 2× graph | 1.004 / 8.977 | 0.426 / 5.959 |
| 2× reused graph | 0.630 / 6.003 | 0.459 / 5.726 |

The 1× reused-image regression at frame 737 took 10.006 ms wall, 9.999 ms snapshot thread CPU and 0.005 ms drain. All other run maxima were at frame zero. Local build activity varied. These small samples do not isolate the reason for rare CPU spikes.

Run `xvfb-run -a build/strict/ShowMIDINative --soak 2` for a paced 1,800-frame run at 30 Hz, paused from frame 250 to 500. At 160 events per frame, 288,000 events passed with unchanged MIDI and zero reported display loss. Before the painter change RSS rose from 14,464 to 17,708 KiB, p95/max 1.830/10.079 ms. Afterward RSS rose from 14,452 to 18,548 KiB by frame 300 and stayed at 18,548 through frame 1,800, p95/max 1.664/5.801 ms. The process includes renderer and allocator storage. The separate `--sustained` model check verified 65,536 allocated slots before reset and zero afterward. Physical hot-unplug remains unmeasured.
