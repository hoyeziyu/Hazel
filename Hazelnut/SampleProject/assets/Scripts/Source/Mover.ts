class Mover extends Hazel.Entity {
	Speed = 4;

	OnUpdate(ts: number): void {
		let x = 0;
		let y = 0;
		if (Hazel.Input.IsKeyPressed(Hazel.KeyCode.W))
			y += 1;
		if (Hazel.Input.IsKeyPressed(Hazel.KeyCode.S))
			y -= 1;
		if (Hazel.Input.IsKeyPressed(Hazel.KeyCode.A))
			x -= 1;
		if (Hazel.Input.IsKeyPressed(Hazel.KeyCode.D))
			x += 1;
		if (x !== 0 || y !== 0) {
			const translation = this.Translation;
			translation.x += x * this.Speed * ts;
			translation.y += y * this.Speed * ts;
			this.Translation = translation;
		}
	}
}

Hazel.register("Sample.Mover", Mover, [
	{ name: "Speed", type: "Float", default: 4 }
]);
