declare namespace Hazel {
	interface Vec2 { x: number; y: number; }
	interface Vec3 { x: number; y: number; z: number; }
	interface Vec4 { x: number; y: number; z: number; w: number; }

	class Entity {
		readonly ID: number;
		Tag: string;
		Translation: Vec3;
		Rotation: Vec3;
		Scale: Vec3;
		Parent: Entity | null;
		readonly Children: Entity[];
		HasComponent(name: string): boolean;
		FindEntityByTag(tag: string): Entity | null;
		Destroy(): void;
		GetRigidBody2D(): {
			GetLinearVelocity(): Vec2;
			SetLinearVelocity(value: Vec2): void;
			ApplyLinearImpulse(impulse: Vec2): void;
			GetGravityScale(): number;
			SetGravityScale(scale: number): void;
		} | null;
		GetRigidBody(): {
			AddForce(force: Vec3): void;
			AddImpulse(impulse: Vec3): void;
			GetLinearVelocity(): Vec3;
			SetLinearVelocity(value: Vec3): void;
		} | null;
		GetAnimation(): {
			GetStateIndex(): number;
			SetStateIndex(value: number): void;
			GetAnimationTime(): number;
			SetAnimationTime(value: number): void;
			GetIsAnimationPlaying(): boolean;
			SetIsAnimationPlaying(value: boolean): void;
		} | null;
		GetAudio(): {
			GetPlayOnAwake(): boolean;
			SetPlayOnAwake(value: boolean): void;
			GetVolume(): number;
			SetVolume(value: number): void;
		} | null;
		GetCamera(): {
			GetVerticalFOV(): number;
			SetVerticalFOV(value: number): void;
		} | null;
		GetText(): {
			GetText(): string;
			SetText(value: string): void;
			GetColor(): Vec4;
			SetColor(value: Vec4): void;
			GetOffsetY(): number;
			SetOffsetY(value: number): void;
		} | null;
	}

	namespace Log {
		function Info(message: string): void;
		function Warn(message: string): void;
	}

	namespace Input {
		function IsKeyPressed(key: number): boolean;
		function IsMouseButtonPressed(button: number): boolean;
		function GetMousePosition(): Vec2;
	}

	namespace KeyCode {
		const A: number;
		const D: number;
		const S: number;
		const W: number;
		const F: number;
		const N: number;
		const Space: number;
		const Escape: number;
		const Left: number;
		const Right: number;
		const Up: number;
		const Down: number;
		const Shift: number;
	}

	namespace MouseButton {
		const Left: number;
		const Right: number;
		const Middle: number;
	}

	namespace Time {
		function GetTimeScale(): number;
		function SetTimeScale(scale: number): void;
	}

	namespace Audio {
		function PlaySoundConfig(handle: string): number;
		function PostEvent(name: string): number;
	}

	namespace RuntimeHUD {
		function SetLine(index: number, text: string): void;
		function Clear(): void;
	}

	namespace RuntimeWorldLabel {
		function Set(index: number, position: Vec3, text: string): void;
		function Clear(): void;
	}

	namespace Scene {
		function FindEntityByTag(tag: string): Entity | null;
		function CreateEntity(tag?: string): Entity | null;
		function DestroyEntity(entity: Entity): void;
		function GetEntities(): Entity[];
		function InstantiatePrefab(
			handle: string,
			translation?: Vec3,
			rotation?: Vec3,
			scale?: Vec3,
			parent?: Entity | null): Entity | null;
	}

	function register(
		name: string,
		ctor: new () => Entity,
		fields?: { name: string; type: string; default?: number | string | boolean }[]): void;
}
