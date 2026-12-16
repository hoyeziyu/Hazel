declare namespace Hazel {
	class Entity {
		readonly ID: number;
		Translation: { x: number; y: number; z: number };
		Rotation: { x: number; y: number; z: number };
		Scale: { x: number; y: number; z: number };
	}

	namespace Log {
		function Info(message: string): void;
	}

	namespace Input {
		function IsKeyPressed(key: number): boolean;
	}

	namespace KeyCode {
		const A: number;
		const D: number;
		const S: number;
		const W: number;
	}

	function register(
		name: string,
		ctor: new () => Entity,
		fields?: { name: string; type: string; default?: number }[]): void;
}
