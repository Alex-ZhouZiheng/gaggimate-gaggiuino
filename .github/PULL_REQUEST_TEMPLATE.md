## What and why

<!-- What does this change, and what problem does it solve? Link the issue if there is one. -->

## How it was tested

<!-- Builds, bench test without mains, lamp dummy load, on a machine (which one, which mains). Attach logs or screenshots. -->

## Checklist

- [ ] All six environments build (`controller-gaggiuino`, `controller-gaggiuino-dev`, `display-sunton8048-gaggiuino`, `display-sunton8048`, `controller`, `display-sim-8048`)
- [ ] Mains outputs: untouched, **or** every write still goes through `coffee::Guard` with the fault latch and generation checks, and the test above covers it
- [ ] No blocking calls added on control paths
- [ ] Unproven hardware facts are marked `// UNVERIFIED:`
- [ ] Docs updated (conversion guide, bring-up notes) where behaviour changed
