"""Run on a dedicated 1920x1080 Xvfb display. Requires xdotool and scrot."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

build = Path(os.environ.get("THAUMATURGE_BUILD", Path(__file__).resolve().parents[1] / "build")).resolve()
out = Path(tempfile.mkdtemp(prefix="thaumaturge-ui-"))
print(out, flush=True)


def xdo(*args):
    return subprocess.check_output(["xdotool", *map(str, args)]).decode().strip()


def click(x, y):
    xdo("mousemove", x, y, "sleep", ".06", "mousedown", 1, "sleep", ".13", "mouseup", 1, "sleep", ".16")


def drag(x, y, target_x, target_y):
    xdo("mousemove", x, y, "sleep", ".10", "mousedown", 1, "sleep", ".18",
        "mousemove", target_x, target_y, "sleep", ".25", "mouseup", 1, "sleep", ".30")


def nav(index):
    click(122 + 199 * index, 75)


def shot(name):
    xdo("mousemove", 4, 4)
    time.sleep(.28)
    subprocess.run(["scrot", "-q", "10", out / (name + ".png")], check=True)


def launch():
    process = subprocess.Popen([build / "thaumaturge_gui"], cwd=out)
    wid = xdo("search", "--sync", "--onlyvisible", "--pid", process.pid, "--name", "Thaumaturge").splitlines()[0]
    time.sleep(.5)
    xdo("windowmove", wid, 0, 0, "windowraise", wid, "windowfocus", wid)
    time.sleep(.65)
    return process, wid


def choose(y, index=0):
    click(940, y)
    select_row(index)


def select_row(index=0):
    for _ in range(index + 2):  # Skip the close control.
        xdo("keydown", "Tab", "sleep", ".075", "keyup", "Tab", "sleep", ".065")
    xdo("keydown", "Return", "sleep", ".075", "keyup", "Return", "sleep", ".16")


def setup(job, race):
    if race == "orc":
        xdo("mousemove", 140, 460, "sleep", ".1", "keydown", "End", "sleep", ".2", "keyup", "End")
        time.sleep(.3)
        click(142, 457)
        click(1180, 156)
        shot("orc")
        click(960, 383)
        shot("guardian")
        select_row(2)
    elif race == "drakari":
        click(152, 548)
        click(1180, 156)
        shot("drakari")
        click(550, 455)  # Fire
        choose(749)
        shot("inheritance")
    else:
        click(153, 164)
        click(1180, 156)
        for y in (475, 551, 598):
            choose(y)
    nav(1)
    shot("attributes")
    nav(2)
    idx = {"warrior": 0, "magus": 2, "ranger": 4, "scion": 8}[job]
    click(150, 164 + 64 * idx)
    shot("class-" + race + job)
    for y in {"warrior": [], "magus": [540], "ranger": [495, 542, 589, 771], "scion": [493]}[job]:
        choose(y)
    xdo("mousemove", 900, 655, "sleep", ".1", "keydown", "End", "sleep", ".25", "keyup", "End")
    time.sleep(.28)
    middle, last, earlier = {
        "warrior": (350, 645, 410), "magus": (355, 650, 445),
        "ranger": (293, 630, 360), "scion": (300, 623, 390),
    }[job]
    click(490, middle)
    click(490, last)
    click(735, last - 74)
    xdo("mousemove", 910, 490, "click", "--repeat", 8, "--delay", 130, 4)
    time.sleep(.28)
    click(490, earlier)
    shot("tree-" + race + job)
    nav(3)
    for y in (294, 373, 452):
        click(220, y)
    shot("skills-" + race + job)
    nav(4)
    shot("arts-" + race + job)


def heat(wid=None):
    click(160, 212)  # Fire
    click(156, 235)  # Contact
    click(160, 211)  # Search all effects
    xdo("type", "--delay", 75, "heat")
    time.sleep(.28)
    drag(150, 273, 650, 440)
    shot("heat" if wid else "cantrip")
    if wid:
        for width, height in [(1024, 720), (1280, 800), (1920, 1080), (1440, 900)]:
            xdo("windowsize", wid, width, height)
            time.sleep(.28)
            shot(f"editor-{width}")
    click(1200, 867)


def staged_psalm():
    click(222, 158)  # Psalms
    click(1280, 232)
    click(160, 212)  # Fire
    click(150, 303)  # Projectile
    click(524, 112)
    click(150, 372)  # Area
    click(830, 111)
    click(166, 211)
    xdo("type", "--delay", 60, "heat")
    click(119, 270)
    shot("bindings")
    select_row()  # Heat on impact
    click(179, 169)  # Clear search
    click(166, 211)
    xdo("type", "--delay", 60, "burning")
    click(119, 270)  # Burning field can only bind to Area
    click(1190, 110)
    click(96, 249)  # Crimson
    shot("themed")
    click(1200, 867)


def exercise(job, race):
    proc, wid = launch()
    name = race + job
    try:
        setup(job, race)
        if job == "magus":
            click(315, 387)
            heat()
        if job in ("magus", "scion"):
            click(1000, 387)
        if name == "humanwarrior":
            click(1280, 232)  # New design
            heat(wid)
            click(1140, 157)  # Alchemy
            click(126, 275)  # Incendiary
            click(322, 429)  # Grenade
            click(118, 556)  # Damage
            click(160, 675)  # Heat
            shot("alchemy")
            click(1200, 795)
            click(126, 275)  # Incendiary
            click(322, 429)  # Grenade
            click(450, 550)  # Formation
            click(670, 663)  # Ice barrier
            shot("formation")
            click(1200, 795)
            click(660, 165)
            click(176, 260)  # Endless
            click(354, 440)  # Saved psalm
            shot("artifice")
            click(165, 518)
            click(165, 632)
            shot("enchanted")
            click(1200, 795)
            shot("saved")
            staged_psalm()
        nav(3)
        click(1167, 163)
        nav(5)
        shot("equipment-" + name)
        if name == "humanwarrior":
            drag(832, 390, 274, 349)
            shot("shop")
            click(650, 392)  # Remove the stack
            click(1036, 400)  # Raise the market counter to two
            drag(832, 390, 274, 349)
            shot("stack")
        nav(6)
        click(257, 170)
        xdo("type", "--delay", 55, name)
        time.sleep(.4)
        click(199, 391)  # Expand the first racial feature.
        shot("sheet-" + name)
        click(1320, 870)
        click(880, 504)
        time.sleep(.45)
        filename = out / (name + ".json")
        if not filename.exists():
            print("Export failed", name, flush=True)
            return False
        with filename.open() as stream:
            subprocess.run([build / "thaumaturge", "--validate"], stdin=stream, stdout=subprocess.DEVNULL, check=True)
        data = json.loads(filename.read_text())
        if name == "humanwarrior":
            assert [item["id"] for item in data["inventory"]] == ["maul"]
            assert data["inventory"][0]["quantity"] == 2
            book = data["designs"]
            assert book["alchemy"][0]["aspect"] == "incendiary"
            assert book["alchemy"][0]["dc"] == 15
            assert book["alchemy"][1]["result"] == "ice_barrier"
            assert not {"batch", "rush", "source_talents"}.intersection(book["alchemy"][1])
            assert book["artifices"][0]["dc"] == 29
            assert book["artifices"][0]["study_by_aspect"]["fire"] == "elemental"
            assert book["alchemy"][0]["use"]["seconds"] == 10
            assert book["artifices"][0]["psalm"] == book["psalms"][0]
            assert book["psalms"][0]["effects"][0]["id"] == "heat"
            staged = book["psalms"][1]
            assert staged["delivery"] == "series"
            assert [(e["id"], e["delivery"], e["stage"]) for e in staged["effects"]] == [
                ("heat", "projectile", 1), ("burning_field", "area_of_effect", 2)]
            assert staged["uri_cost"] == 7 and staged["descriptors"]["appearance"] == "crimson"
        if job == "warrior":
            assert "warrior_background" not in data["class_features"]
        if job == "magus":
            assert data["thaumaturgy"]["cantrips"][0]["effects"][0]["id"] == "heat"
        if job == "scion":
            assert "thaumetic_battery" in data["class_features"]
        if race == "drakari":
            heart = data["racial_effects"]["heartfire"]
            assert heart["elemental_aspect"] == "fire" and not heart["requires_psalm"]
            assert "heartfire" not in data.get("designs", {})
            assert heart["free_effect_uri_equivalent_limit"] == 2
        if race == "orc":
            assert data["racial_choices"]["guardian_spirit"] == "crusher"
        print(name, "validated", list(data.get("designs", {})), flush=True)
        return data["identity"]["class"] == job and data["identity"]["race"] == race
    finally:
        proc.terminate()
        proc.wait()


if __name__ == "__main__":
    routes = [("warrior", "orc"), ("warrior", "drakari"), ("warrior", "human"), ("magus", "human"), ("ranger", "human"), ("scion", "human")]
    results = [exercise(job, race) for job, race in routes]
    assert all(results)
