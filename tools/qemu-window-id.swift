// SPDX-License-Identifier: MIT
// Copyright (c) 2026 John Knipper
// Print the CGWindowID of the on-screen QEMU window (largest one), for
// `screencapture -l`. usage: swift tools/qemu-window-id.swift
import CoreGraphics
let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
var best: (Int, Double) = (0, 0)
for w in list {
    let owner = (w[kCGWindowOwnerName as String] as? String ?? "").lowercased()
    guard owner.contains("qemu") else { continue }
    let b = w[kCGWindowBounds as String] as? [String: Double] ?? [:]
    let area = (b["Width"] ?? 0) * (b["Height"] ?? 0)
    if area > best.1, let id = w[kCGWindowNumber as String] as? Int { best = (id, area) }
}
if best.0 == 0 { exit(1) }
print(best.0)
