class Rotator extends Hazel.Entity {
	Speed = 1.5;

	OnCreate(): void {
		Hazel.Log.Info("Rotator attached to entity " + this.ID);
	}

	OnUpdate(ts: number): void {
		const rotation = this.Rotation;
		rotation.y += this.Speed * ts;
		this.Rotation = rotation;
	}
}

Hazel.register("Sample.Rotator", Rotator, [
	{ name: "Speed", type: "Float", default: 1.5 }
]);
