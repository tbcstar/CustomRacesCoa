# r25 gate (docs): the r24 record and the r24 contract test must stop claiming that the joint anchor
# was the root-cause fix, or a later session will read the superseded claim as authority.
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
R24_TEST = os.path.join(ROOT, "Tools", "__tests__", "r24_body_shape_contract.test.mjs")
R24_TECH = os.path.join(ROOT, "docs", "teamflow", "20261221-r24", "TECHNICAL.md")
STALE_CLAIM = "真实根因已定位并修复"
JOINT_ANCHOR = "C3Vector at = joint"
REST_ANCHOR = "C3Vector at = restPivot * boneMatrix;"
REST_ANCHOR_DOC = "restPivot * boneMatrix"
FAILS = []


def fail(msg):
    FAILS.append(msg)
    print("FAIL " + msg)


def read(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read()


def section_04(text):
    start = text.find("### 0.4")
    if start < 0:
        return ""
    end = text.find("\n## ", start)
    return text[start:] if end < 0 else text[start:end]


def residual_paragraph(section):
    start = section.find("**残留（如实）**")
    if start < 0:
        return ""
    rest = section[start + 1:]
    stop = rest.find("\n\n**")
    return rest if stop < 0 else rest[:stop]


def check_test():
    source = read(R24_TEST)
    # A positive includes() on the joint anchor is the stale claim; a doesNotMatch regex guard on it is the fix.
    if "includes(\"" + JOINT_ANCHOR in source:
        fail("the r24 contract test still asserts the joint anchor")
    if "includes(\"" + REST_ANCHOR + "\")" not in source:
        fail("the r24 contract test no longer asserts the rest-pivot anchor")
    print("r24 contract test: joint anchor gone, rest pivot asserted")


def check_technical():
    section = section_04(read(R24_TECH))
    if not section:
        fail("docs/teamflow/20261221-r24/TECHNICAL.md has no 0.4 section")
        return
    if STALE_CLAIM in section:
        fail("0.4 still claims: " + STALE_CLAIM)
    if "已被取代" not in section:
        fail("0.4 does not mark the joint-anchor conclusion as superseded")
    if "不成立" not in section:
        fail("0.4 does not retract the r24 self-assessment")
    if REST_ANCHOR_DOC not in section:
        fail("0.4 does not state the rest-pivot fix shape")
    if "0.0000" not in section:
        fail("0.4 carries no r25 recompute numbers (anchored jointGap 0.0000)")
    residual = residual_paragraph(section)
    if not residual:
        fail("0.4 has no residual paragraph, the remaining error would be left unexplained")
    elif "twist" in residual.lower():
        fail("0.4 still files the twist branch as an unaddressed residual")
    if "实机验证通过" in section:
        fail("0.4 claims the manual in-client verification passed")
    print("r24 TECHNICAL.md 0.4: superseded, rest pivot stated, recompute numbers present, twist not a residual")


def main():
    check_test()
    check_technical()
    print("RESULT: " + ("PASS" if not FAILS else "FAIL (%d)" % len(FAILS)))
    return 0 if not FAILS else 1


if __name__ == "__main__":
    sys.exit(main())
