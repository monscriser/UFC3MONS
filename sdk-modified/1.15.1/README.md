# ReXGlue runtime changes in 1.15.1

Full copies of the two runtime files that changed, from `src/system/` of the ReXGlue SDK:

- `xthread.cpp`: the "Too few processor cores" warning is written once instead of about 120 times a second (issue #43).
- `function_dispatcher.cpp`: a game call through a null function pointer is skipped and logged with its caller instead of
  closing the game (issue #43). Turn it off with `--ufc_null_call_guard=false`.
