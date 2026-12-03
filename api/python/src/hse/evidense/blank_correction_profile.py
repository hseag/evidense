# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: (c) 2025 HSE AG, <opensource@hseag.com>

import json

from .constants import DictKeys
from .measurement import BlankCorrection


class BlankCorrectionProfile:
    """A reusable blank-correction profile with an optional comment."""

    def __init__(self, blank_correction, comment=None):
        """Initialize a profile from a blank correction and an optional comment."""
        self.blank_correction = blank_correction
        self.comment = comment

    def __repr__(self):
        return "blank_correction:{} comment:{}".format(self.blank_correction, self.comment)

    def save(self, filename):
        """Save the profile as JSON."""
        with open(filename, "w") as handle:
            json.dump(self.to_json(), handle, indent=2)

    @staticmethod
    def load(filename):
        """Load a profile from a JSON file."""
        with open(filename, "rb") as handle:
            return BlankCorrectionProfile.from_json(json.load(handle))

    def to_json(self):
        """Convert the profile to a JSON-compatible dictionary."""
        if self.blank_correction is None:
            raise ValueError("Blank correction profile has no blank correction")
        return {
            DictKeys.COMMENT: self.comment,
            DictKeys.BLANK_CORRECTION: self.blank_correction.to_json(),
        }

    @staticmethod
    def from_json(node):
        """Create a profile from a JSON dictionary."""
        if node is None:
            raise ValueError("Blank correction profile JSON node is missing")
        if not isinstance(node, dict):
            raise TypeError("Blank correction profile JSON node must be a dict")

        blank_correction_node = node.get(DictKeys.BLANK_CORRECTION)
        if blank_correction_node is None:
            raise ValueError("Blank correction profile JSON does not contain a blank correction")

        return BlankCorrectionProfile(
            BlankCorrection.from_json(blank_correction_node), node.get(DictKeys.COMMENT)
        )

    @staticmethod
    def from_run(filename, comment=None):
        """Create a profile from a JSON data file on disk."""
        with open(filename, "rb") as handle:
            return BlankCorrectionProfile.from_run_json(json.load(handle), comment)

    @staticmethod
    def from_run_json(node, comment=None):
        """Create a profile from JSON run data."""
        if node is None:
            raise ValueError("Run JSON node is missing")
        if not isinstance(node, dict):
            raise TypeError("Run JSON node must be a dict")

        parameters = node.get(DictKeys.PARAMETERS)
        if parameters is None:
            raise ValueError("Run JSON does not contain parameters")

        profile = BlankCorrectionProfile.from_json(parameters)
        if comment is not None:
            profile.comment = comment
        return profile
