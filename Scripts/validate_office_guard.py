"""Compatibility entry point for the current guard patrol review; run in an isolated editor."""
from pathlib import Path
script = Path(__file__).with_name("validate_guard_patrol.py")
exec(compile(script.read_text(encoding="utf-8"), str(script), "exec"), globals())
