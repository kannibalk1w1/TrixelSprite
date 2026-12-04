# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Frame playback shared by TrixelCanvas2D and TrixelCanvas3D: tags with
# forward, reverse and ping-pong direction, and frame durations in ms.
@tool
class_name TrixelAnimation
extends RefCounted

var tag := {}
var step := 1
var time_left := 0.0


## Starts a tag by name, or all frames when there is no such tag.
## Returns the first frame to show.
func start(tags: Array, tag_name: String, frame_count: int, durations: PackedInt32Array) -> int:
	tag = {}
	for t in tags:
		if t["name"] == tag_name:
			tag = t
	if tag.is_empty():
		tag = { "name": "", "from": 0, "to": max(frame_count - 1, 0), "direction": "forward" }
	step = -1 if tag["direction"] == "reverse" else 1
	var first: int = tag["to"] if step < 0 else tag["from"]
	time_left = duration(durations, first)
	return first


## Moves the time forward by delta seconds. Returns the frame to show.
## The name of the tag is added to "finished" each time it reaches its end.
func update(delta: float, frame: int, frame_count: int, durations: PackedInt32Array, finished: Array) -> int:
	time_left -= delta
	while time_left <= 0.0:
		frame = _next(frame, frame_count, finished)
		time_left += duration(durations, frame)
	return frame


func _next(frame: int, frame_count: int, finished: Array) -> int:
	var a: int = tag.get("from", 0)
	var b: int = tag.get("to", frame_count - 1)
	if a == b:
		return frame
	var next := frame + step
	if next > b or next < a:
		if tag.get("direction") == "pingpong":
			step = -step
			next = frame + step
		else:
			next = a if step > 0 else b
		finished.append(tag.get("name", ""))
	return next


static func duration(durations: PackedInt32Array, f: int) -> float:
	return (durations[f] if f < durations.size() else 100) / 1000.0
