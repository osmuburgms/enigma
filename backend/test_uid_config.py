import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))

from game_logic import GameLogic, AttributeType


class DummyMQTT:
    def publish(self, *args, **kwargs):
        pass


def test_reset_uid_matches_configured_card():
    assert GameLogic.SPECIAL_UID == "FC 98 24 49"


def test_registered_uids_match_expected_mapping():
    game = GameLogic(DummyMQTT())
    expected = {
        "73 77 06 05": (AttributeType.COLOR, "Rojo"),
        "33 07 18 05": (AttributeType.NATIONALITY, "Inglés"),
        "A3 A6 D0 04": (AttributeType.PET, "Perro"),
        "B3 C8 56 06": (AttributeType.FOOD, "Té"),
        "F3 F1 15 05": (AttributeType.DULCES, "chocolate"),
    }

    for uid, (expected_type, expected_value) in expected.items():
        tag = game.db.rfid_tags[uid]
        assert tag["type"] == expected_type.value
        assert tag["value"] == expected_value
