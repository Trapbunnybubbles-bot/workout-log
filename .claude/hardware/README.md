# Hardware agents

Six Claude Code agents in `../agents/`. Ask for one by name, or describe the task.

| Agent | Example |
|---|---|
| `datasheet` | Use the datasheet agent on hw/datasheets/tmp117.pdf |
| `schematic-reviewer` | Use schematic-reviewer on board.net |
| `bom` | Use the bom agent on bom.csv for 200 boards |
| `bringup-test` | Use bringup-test to write the rev A bring-up plan |
| `firmware-interface` | Use firmware-interface to compare board.net with src/pins.h |
| `requirements-change` | Use requirements-change: what does swapping U3 affect? |

Run `datasheet` first. When another agent returns "Datasheet requests", Claude
should run `datasheet` for them and then continue that agent.

**Use in another project:** copy `.claude/agents` and `.claude/hardware` into it.
For every project on your computer, copy both folders into `~/.claude/` instead.

**Your rules:** edit `checklist.md`, or put a project-specific one at
`hw/checklist.md`. File formats are in `conventions.md`.

**Needs:** Python 3.9+ and `pdftotext` (poppler-utils). Scripts that control
instruments also need PyVISA or pyserial.
