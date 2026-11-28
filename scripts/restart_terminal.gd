extends Button
@onready var terminal = $"../../../../../../Editor_Container/VSplitContainer".find_child("*Host")
@export var cooldown = 1.0
signal set_new_terminal_properties


func _on_pressed() -> void:
	terminal.endTerminal()
	set_new_terminal_properties.emit()
	terminal.startTerminal()
	disabled = true
	await get_tree().create_timer(cooldown).timeout
	disabled = false
	
