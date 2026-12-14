#!/usr/bin/env python3
"""Summarize existing per-node terminal CSV and OMNeT++ scalar results."""

import argparse
import collections
import csv
import json
import pathlib
import re
import statistics


ROOT = pathlib.Path(__file__).resolve().parents[1]
SCENARIOS = {
    "HarbourProtection": {
        "caption": "Harbour Protection Scenario Results",
        "label": "tab:harbour-protection-results",
        "csv": "simulations/HarbourProtection/results/terminal-messages.csv",
        "sca": "simulations/HarbourProtection/results/HarbourFerryOneWeekBoatPresent-#0.sca",
        "module": "HarbourProtectionNetwork.battery",
        "nodes": list("abcdefg"),
        "display_nodes": list("abcdefg"),
        "message_types": ("Alert", "Status"),
        "phy_field": "framesPhyErrorDropped:count",
        "per_field": "framesReceiverPerDropped:count",
        "receiver_modules": [
            "HarbourProtectionNetwork.r1.acousticGateway",
            "HarbourProtectionNetwork.r2.acousticGateway",
            "HarbourProtectionNetwork.r3.acousticGateway",
        ],
        "receiver_phy_field": "framesPhyErrorDropped:count",
        "receiver_per_field": "framesReceiverPerDropped:count",
        "sample_field": None,
        "duration_field": None,
        "duration_scale_to_ms": None,
    },
    "AntiSubmarine": {
        "caption": "Anti-Submarine Scenario Results",
        "label": "tab:antisubmarine-results",
        "csv": "simulations/AntiSubmarine/results/terminal-messages.csv",
        "sca": "simulations/AntiSubmarine/results/AntiSubmarineBoatPresent-#0.sca",
        "module": "AntiSubmarineNetwork.mobile",
        "nodes": list("abcdefg"),
        "display_nodes": [f"n{i}" for i in range(7)],
        "message_types": ("Status60", "Status180"),
        "phy_field": "phyErrorDrops:count",
        "per_field": "receiverPerDrops:count",
        "receiver_modules": ["AntiSubmarineNetwork.receiver.acousticApp"],
        "receiver_phy_field": "phyErrorDrops:count",
        "receiver_per_field": "receiverPerDrops:count",
        "sample_field": "detector_sample_available",
        "duration_field": "signal_present_ms",
        "duration_scale_to_ms": 1.0,
    },
    "ArcticSurveillance": {
        "caption": "Arctic Surveillance Scenario Results",
        "label": "tab:arctic-surveillance-results",
        "csv": "simulations/ArcticSurveillance/results/terminal-messages.csv",
        "sca": "simulations/ArcticSurveillance/results/ArcticSurveillanceBoatPresent-#0.sca",
        "module": "ArcticSurveillanceNetwork.battery",
        "nodes": ["n0", "n1", "n2"],
        "display_nodes": ["n0", "n1", "n2"],
        "message_types": None,
        "phy_field": "phyErrorDrops:count",
        "per_field": "receiverPerDrops:count",
        "receiver_modules": ["ArcticSurveillanceNetwork.receiver.acousticApp"],
        "receiver_phy_field": "phyErrorDrops:count",
        "receiver_per_field": "receiverPerDrops:count",
        "sample_field": "sensor_sample_available",
        "duration_field": "signal_present_s",
        "duration_scale_to_ms": 1000.0,
    },
}


def numeric_summary(values):
    if not values:
        return {"n": 0, "min": None, "mean": None, "max": None}
    return {
        "n": len(values),
        "min": min(values),
        "mean": statistics.mean(values),
        "max": max(values),
    }


def read_scalars(path):
    scalars = {}
    pattern = re.compile(r"^scalar (\S+) (.+?) (\S+)$")
    for line in path.read_text(errors="replace").splitlines():
        match = pattern.match(line)
        if match:
            scalars[(match.group(1), match.group(2))] = float(match.group(3))
    return scalars


def summarize(scenario):
    config = SCENARIOS[scenario]
    rows = list(csv.DictReader((ROOT / config["csv"]).open(newline="", encoding="utf-8")))
    scalars = read_scalars(ROOT / config["sca"])
    groups = collections.defaultdict(list)
    for row in rows:
        groups[row["source_node_id"]].append(row)

    def summarize_rows(selected):
        delays = [float(row["sim_time_s"]) - float(row["sent_at_s"])
                  for row in selected if row.get("sent_at_s")]
        statuses = collections.Counter(row.get("boat_detected", "missing") or "missing" for row in selected)
        sample_counts = None
        if config["sample_field"]:
            sample_counts = collections.Counter(
                row.get(config["sample_field"], "missing") or "missing" for row in selected
            )
        duration_summary = None
        if config["duration_field"]:
            field = config["duration_field"]
            scale = config["duration_scale_to_ms"]
            durations = [float(row[field]) * scale for row in selected if row.get(field)]
            duration_summary = numeric_summary(durations)
        return {
            "delivered_records": len(selected),
            "delay_s": numeric_summary(delays),
            "message_types": collections.Counter(row.get("message_type", "") for row in selected),
            "boat_detected": {key: statuses.get(key, 0) for key in ("YES", "NO", "UNKNOWN")},
            "sample_available": dict(sample_counts) if sample_counts is not None else None,
            "signal_present_ms": duration_summary,
        }

    output_nodes = []
    for index, (node, display_node) in enumerate(zip(config["nodes"], config["display_nodes"])):
        rows_for_node = groups[node]
        module = f"{config['module']}[{index}]"
        app_module = f"{module}.app"
        detector_module = f"{module}.detector"
        output_nodes.append({
            "node": display_node,
            **summarize_rows(rows_for_node),
            "node_drops_raw": {
                "phy": scalars.get((app_module, config["phy_field"])),
                "receiver_per": scalars.get((app_module, config["per_field"])),
                "phy_source": f"{app_module} {config['phy_field']}",
                "receiver_per_source": f"{app_module} {config['per_field']}",
            },
            "noise_samples_raw": scalars.get((detector_module, "acousticNoiseSamples:count")),
            "noise_samples_source": f"{detector_module} acousticNoiseSamples:count",
        })

    receiver_drops = []
    for module in config["receiver_modules"]:
        receiver_drops.append({
            "module": module,
            "phy": scalars.get((module, config["receiver_phy_field"])),
            "per": scalars.get((module, config["receiver_per_field"])),
            "phy_field": config["receiver_phy_field"],
            "per_field": config["receiver_per_field"],
        })

    all_row = summarize_rows(rows)
    all_row["node_drops_raw"] = None
    all_row["receiver_drops_raw"] = receiver_drops
    all_row["noise_samples_raw_sum"] = sum(node["noise_samples_raw"] or 0 for node in output_nodes)
    return {
        "scenario": scenario,
        "csv_source": config["csv"],
        "sca_source": config["sca"],
        "nodes": output_nodes,
        "all_receivers": all_row,
    }


def format_count(value):
    return f"{value:,}"


def format_latex_table(summary):
    config = SCENARIOS[summary["scenario"]]
    types = config["message_types"]
    delivery_header = (
        f"Delivered packets ({types[0]} / {types[1]})"
        if types else "Delivered packets (type breakdown)"
    )
    column_spec = (
        r">{\raggedright\arraybackslash}p{0.12\linewidth}"
        r">{\raggedright\arraybackslash}p{0.19\linewidth}"
        r">{\raggedright\arraybackslash}p{0.15\linewidth}"
        r">{\raggedright\arraybackslash}p{0.09\linewidth}"
        r">{\raggedright\arraybackslash}p{0.09\linewidth}"
        r">{\raggedright\arraybackslash}p{0.24\linewidth}"
    )
    lines = [
        r"\begin{table}[htbp]",
        r"\centering",
        rf"\caption{{{config['caption']}}}",
        rf"\label{{{config['label']}}}",
        r"\small",
        rf"\begin{{tabular}}{{{column_spec}}}",
        r"\hline",
        rf"\textbf{{Node / receiver}} & \textbf{{{delivery_header}}} & \textbf{{Mean packet delay (s)}} & \textbf{{PHY drops}} & \textbf{{PER drops}} & \textbf{{Boat-detection flags in delivered packets (YES / NO / UNKNOWN)}} \\",
        r"\hline",
    ]

    def format_row(node, row, is_all_receivers=False):
        delivered = row["delivered_records"]
        if types:
            breakdown = " / ".join(format_count(row["message_types"].get(kind, 0)) for kind in types)
            delivery = f"{format_count(delivered)} ({breakdown})"
        else:
            delivery = f"{format_count(delivered)} (type unavailable)"
        mean_delay = f"{row['delay_s']['mean']:.6f}"
        if is_all_receivers:
            phy = sum(drop["phy"] or 0 for drop in row["receiver_drops_raw"])
            per = sum(drop["per"] or 0 for drop in row["receiver_drops_raw"])
        else:
            phy = row["node_drops_raw"]["phy"]
            per = row["node_drops_raw"]["receiver_per"]
        drops = [format_count(int(value)) if value is not None else "N/A" for value in (phy, per)]
        flags = " / ".join(format_count(row["boat_detected"][key]) for key in ("YES", "NO", "UNKNOWN"))
        cells = [node, delivery, mean_delay, *drops, flags]
        if is_all_receivers:
            cells = [rf"\textbf{{{cell}}}" for cell in cells]
        return " & ".join(cells) + r" \\" 

    for node in summary["nodes"]:
        lines.append(format_row(node["node"], node))
    lines.append(format_row("All receivers", summary["all_receivers"], is_all_receivers=True))
    lines.extend([r"\hline", r"\end{tabular}", r"\end{table}"])
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scenario", choices=SCENARIOS, action="append",
                        help="scenario to summarize; repeat to select several (default: all)")
    parser.add_argument("--format", choices=("latex", "json"), default="latex",
                        help="output copyable LaTeX tables (default) or source-summary JSON")
    args = parser.parse_args()
    selected = args.scenario or list(SCENARIOS)
    summaries = [summarize(scenario) for scenario in selected]
    if args.format == "json":
        print(json.dumps(summaries, indent=2))
    else:
        print("\n\n".join(format_latex_table(item) for item in summaries))


if __name__ == "__main__":
    main()
