// Made by tools\t7_settings.py from mod.toml: change it there and run the tool again
#pragma once
static const t7keys::Setting kSettings[] = {
    {"mod on", "true", "Turn this mod on", "Off: this mod does nothing, as if it were not installed. Your settings are kept.", "", t7keys::kSwitch, 0, 0, 0, 0, "", ""},
    {"open key", "Ctrl+F11", "", "", "", t7keys::kKey, 0, 0, 0, 0, "", ""},
    {"panel", "true", "Small scoreboard at the left", "The small scoreboard at the left edge. Without it the key still opens the big one.", "", t7keys::kSwitch, 0, 0, 0, 0, "", ""},
    {"panel height", "40", "How far down it sits", "How far down the screen the scoreboard starts.", "", t7keys::kSlider, 0, 5, 90, 1, "%.0f%%", ""},
    {"animations", "true", "Moving scoreboard", "The scoreboard slides and counts up. Off keeps it still.", "", t7keys::kSwitch, 0, 0, 0, 0, "", ""},
    {"achievement messages", "true", "Messages about badges", "A slip on the screen when you earn a badge, a line to the others in your session, and theirs to you. When it is off, badges still count and show on the cards.", "", t7keys::kSwitch, 0, 0, 0, 0, "", ""},
    {"buy modded vehicles", "false", "Modded vehicles: buy first", "When you host: each player buys a modded vehicle, trailer or attachment once, in the SHOP tab of the station, before the station brings it. Else all of them are free.", "", t7keys::kOwn, t7keys::kHost, 0, 0, 0, "", ""},
    {"modded vehicle price", "75000", "Price of a modded vehicle", "Counts when modded vehicles have to be bought. 0 is free.", "", t7keys::kSlider, t7keys::kHost, 0, 500000, 5000, "$%.0f", ""},
    {"modded trailer price", "30000", "Price of a modded trailer", "Counts when modded vehicles have to be bought. 0 is free.", "", t7keys::kSlider, t7keys::kHost, 0, 250000, 2500, "$%.0f", ""},
    {"modded attachment price", "10000", "Price of a modded attachment", "Counts when modded vehicles have to be bought. 0 is free.", "", t7keys::kSlider, t7keys::kHost, 0, 100000, 1000, "$%.0f", ""},
    {"share profile", "true", "Friends can see my card", "Friends in your session see your card: hours in each machine, personal bests, ores, badges, upgrade levels and the machine you are in. When it is off they see only your name, scores, deliveries, contests won and cheers.", "", t7keys::kSwitch, 0, 0, 0, 0, "", ""},
    {"upgrades", "false", "Upgrades: off", "When you host: everyone can buy upgrades for the machines they drive, from their own money.", "", t7keys::kOwn, t7keys::kHost, 0, 0, 0, "", ""},
    {"highest upgrade level", "10", "Highest upgrade level", "The highest level that works in your game, for everyone. A level is about 5 percent more power, force and speed, so 10 is half as much again.", "", t7keys::kSlider, t7keys::kHost, 1, 10, 1, "%.0f", ""},
    {"only who delivers is paid", "true", "Pay: who delivers", "When you host: the player who sells a load gets all of its money, and a load-out truck pays the players who filled it. Else everyone gets a share of every delivery.", "", t7keys::kOwn, t7keys::kHost, 0, 0, 0, "", ""},
    {"teleporting", "allowed", "Teleporting: allowed", "When you host: whether players and vehicles can be brought back with Backspace and the RESPAWN tab of the station, and whether it costs money.", "", t7keys::kOwn, t7keys::kHost, 0, 0, 0, "", ""},
    {"respawn cost", "500", "First respawn from far away", "Counts when teleporting is at a cost. 0 is free.", "", t7keys::kSlider, t7keys::kHost, 0, 10000, 100, "$%.0f", ""},
    {"respawn cost climb", "50", "Each next one costs more", "How much more each next respawn costs. 50 percent makes $500, $750, $1,130, $1,690.", "", t7keys::kSlider, t7keys::kHost, 0, 300, 5, "%.0f%%", ""},
    {"respawn cost cools", "20", "Price goes down again after", "After so much play without a respawn the price goes one step down again. 0 is never.", "", t7keys::kSlider, t7keys::kHost, 0, 120, 5, "%.0f min", ""},
    {"pay for rescues", "true", "Pay for rescues from mud", "When you host, with the mod Mud Town: who pulls another player's stuck machine out of the mud with a chain or a winch is paid. At most once in 15 minutes for the same two players.", "", t7keys::kSwitch, t7keys::kHost, 0, 0, 0, "", ""},
    {"rescue pay", "1500", "A rescue pays", "What one rescue from the mud pays.", "", t7keys::kSlider, t7keys::kHost, 250, 10000, 250, "$%.0f", ""}};
