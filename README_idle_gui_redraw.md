Idle GUI redraw and the node graph render state timer
=====================================================

Why this file exists
--------------------

Natron used to consume GPU continuously while doing nothing: with a project
loaded, no render running and the window sitting unfocused in the background,
the process still showed permanent GPU 3D engine activity. This file records
the cause, the fix, and the measurements, so the behaviour is not
reintroduced.

The cause
---------

`NodeGraph`'s `refreshRenderStateTimer` was connected *and started* in the
`NodeGraph` constructor at `NATRON_NODES_RENDER_STATE_REFRESH_INTERVAL_MS`
(300ms) and never stopped. Every tick,
`NodeGraph::onRefreshNodesRenderStateTimerTimeout()` walked every `NodeGui` in
the graph and called `refreshRenderingIndicator()`. Every refresher on that
path repainted unconditionally rather than only on a change:

* `NodeGui::refreshStateIndicator()` guarded the indicator's *visibility*
  transitions but fell through to a bare `update()` in the steady state, so
  every node repainted 3.3 times a second forever.
* `DotGui::refreshStateIndicator()` did the same for Dots.
* `Edge::turnOnRenderingColor()`, `turnOffRenderingColor()` and
  `setUseSelected()` each assigned a member and called `update()` with no
  comparison, so every edge repainted on every tick as well.
* `ViewerTab::refreshViewerRenderingState()` re-applied `iconRefreshOff` to
  the refresh button on every tick while idle.

That is a GUI cost, not a GPU cost, on its own. It becomes a GPU cost because
`ViewerGL` is a `QOpenGLWidget`. Qt documents that once a `QOpenGLWidget` is
present in a widget hierarchy, the contents of the whole top level window are
flushed via OpenGL based compositing. So a repaint of an unrelated raster
widget in that window still re-presents the GL composited surface through the
GPU. A permanent 300ms repaint sweep therefore reads as permanent GPU 3D
engine load, even with the application in the background.

The fix
-------

Three commits on `fix/idle-gui-redraw`, in order.

1. **Change guards.** `Edge`'s colour and selection setters early return when
   the member already holds the requested value. `NodeGui::refreshStateIndicator()`
   caches the colour it last applied and repaints only when the colour or the
   visibility actually changes. `DotGui::refreshStateIndicator()` drops its
   unconditional repaint, since only the indicator's visibility can change
   there. `ViewerTab` routes its refresh button icon through
   `ViewerTabPrivate::setRefreshButtonIcon()`, which calls `setIcon()` only on
   a transition. Behaviour on a real state change is unchanged.

2. **Event driven updates.** `Engine/Node` already emitted `renderingStarted()`,
   `renderingEnded()`, `inputNIsRendering(int)` and
   `inputNIsFinishedRendering(int)`, and nothing in `Gui/` listened. Each
   `NodeGui` now connects to its own node's four signals in
   `NodeGui::initialize()`, with `Qt::QueuedConnection` because the Engine
   emits them from render threads. A node signal refreshes that node; an input
   signal refreshes that input's edge. Wiring in `initialize()` means a node
   created during a render participates immediately, and `QObject` removes the
   connections when the `NodeGui` is destroyed, so a node removed during a
   render needs no explicit cleanup.

3. **The timer becomes a watchdog.** The constructor only connects the timer.
   `NodeGraph::ensureRenderStateWatchdogRunning()` starts it, called from the
   `NodeGui` render state slots. Each tick still performs the full guarded
   sweep, then stops the timer only if no `NodeGui` reports render activity.

Why the sweep is kept
---------------------

`Node::notifyRenderingStarted()` and `Node::notifyInputNIsRendering()` rate
limit their signals: they emit, and increment the counter, only when enough
time has passed *or* the counter is currently 0. So during a busy render some
transitions never reach the per-node slots. The 300ms sweep, which now runs
only while a render is in progress, is what catches those. Since every
refresher it calls is change guarded, a sweep that finds nothing new repaints
nothing.

Why stopping the timer is safe
------------------------------

Two Engine facts, both verified in `Engine/Node.cpp` and
`Engine/EffectInstance.cpp`:

* A counter going from 0 to 1 **always** emits, because the rate limit is
  skipped when the counter is 0. So a render that begins after the watchdog
  stopped is guaranteed to restart it. The watchdog can never miss an
  idle to rendering transition.
* `EffectInstance::NotifyRenderingStarted_RAII` and
  `NotifyInputNRenderingStarted_RAII` call the matching `notify*Ended` only
  when the start actually emitted (`_didEmit` / `_didGroupEmit`). Counters are
  therefore balanced and cannot leak upwards and strand the watchdog, and they
  unwind on an aborted render exactly as on a normal return.

The stop condition reads the counters (`Node::getIsNodeRenderingCounter()` and
`Node::getIsInputNRenderingCounter(int)`, via `NodeGui::hasActiveRenderState()`),
never signal bookkeeping. Overlapping renders on several nodes therefore keep
the watchdog alive until the last counter drops.

Everything the sweep used to refresh that is *not* render state already has
its own change triggered call site, so no refresh is lost while the timer is
stopped: selection via `NodeGui::setUserSelected()`, persistent error and
warning messages via `NodeGui::onPersistentMessageChanged()`, and the merge
hint via `NodeGui::setMergeHintActive()`. `_selected` is assigned in exactly
one place, and that place refreshes.

Measurements
------------

Protocol: `the idle benchmark project` (several G'MIC nodes plus a Viewer) loaded through
`Natron-Build-Test.cmd`, the project left to finish loading and running its
initial viewer render, the window then left on screen in the background and
not minimised with nothing rendering, then 60 one second samples of
`\GPU Engine(pid_<PID>*)\Utilization Percentage` summed over the process's
engine instances, plus the process's own CPU time across the same window.
The background condition is not assumed: each run records the foreground
window's owning process id and confirms it is not Natron's. Machine: RTX
5090, Windows 11.

| build | 3D engine avg | max | min | samples > 0.05% | process CPU |
|---|---|---|---|---|---|
| before the fix | 1.424% | 2.195% | 0.241% | 60 of 60 | 1.390% of one core |
| 1, change guards | 0.000% | 0.000% | 0.000% | 0 of 60 | 0.077% |
| 2, event driven | 0.000% | 0.000% | 0.000% | 0 of 60 | 0.103% |
| 3, watchdog timer | 0.000% | 0.000% | 0.000% | 0 of 60 | 0.000% to 0.078% |

The residual CPU in rows 1 and 2 is the 300ms sweep itself, which no longer
repaints anything but still ran. With the watchdog the process consumes no
GPU at all and no reliably measurable CPU while idle: four repeats of the
final row read 0.00, 0.02, 0.05 and 0.12 seconds of CPU over roughly 60
seconds of wall clock each, against 0.84 seconds for the same window before
the fix. Every one of those repeats read 0.000% on the 3D engine in all 60
samples.

Renders still do work, and the GPU still goes back to zero afterwards. On the
final build, a 110 second sample started 8 seconds after launch, spanning the
project load and the initial viewer render, read 0.000% for 68 seconds, then
0.161% and 5.391% as the viewer render landed, then 0.000% for the remaining
40 seconds. The same process had consumed 21.16 seconds of CPU on startup,
project load and that render before the idle window in which it consumed
none.

What still needs a human eye
----------------------------

The measurements above cover idle cost and prove that a render happens and
then stops costing anything. The following are visual and were not automated:

* The render indicator appears on a node the moment its render starts.
* The indicator clears the moment the render ends, on every node.
* Input edges take the rendering colour while their upstream node renders,
  and return to normal afterwards.
* Overlapping renders on several nodes: every indicator clears, none is left
  stuck on after the last render ends.
* Aborting a render mid flight clears every indicator and edge colour.
* Adding and removing nodes while a render is in progress.
* The Viewer's refresh button switches to its active icon during a render and
  back afterwards, and the elapsed time label still reports on completion.
