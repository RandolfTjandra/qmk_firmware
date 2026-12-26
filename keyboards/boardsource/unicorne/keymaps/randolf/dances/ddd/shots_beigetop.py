"""The camera stays on one member for the whole song (tools/dance/members.py works out where)."""
from members import shots
globals().update(shots(__file__, 'C'))
