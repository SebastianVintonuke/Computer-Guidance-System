/** A hidden tab stops the frames, and the flight must not jump forward when it comes back */
const MAX_FRAME_MS = 250;

/**
 * Plays a flight in real time, between its first and its last moment.
 *
 * The current moment lives here and nowhere else: every component reads it from the player, and
 * moves it only by asking the player to.
 */
export class FlightPlayer {
	readonly #startUs: number;
	readonly #endUs: number;

	#currentUs = $state(0);
	#playing = $state(false);

	#frame: number | undefined;
	#lastFrameMs = 0;

	public constructor(startUs: number, endUs: number) {
		this.#startUs = startUs;
		this.#endUs = endUs;
		this.#currentUs = startUs;
	}

	/** The moment of the flight being shown */
	public get currentUs(): number {
		return this.#currentUs;
	}

	public get playing(): boolean {
		return this.#playing;
	}

	/** Plays or pauses; playing from the last moment starts over */
	public togglePlaying(): void {
		if (this.#playing) {
			this.pause();
			return;
		}

		if (this.#currentUs >= this.#endUs) this.#currentUs = this.#startUs;

		this.#playing = true;
		this.#lastFrameMs = performance.now();
		this.#frame = requestAnimationFrame(this.#tick);
	}

	public pause(): void {
		this.#playing = false;

		if (this.#frame !== undefined) cancelAnimationFrame(this.#frame);
		this.#frame = undefined;
	}

	/** Jumps to a moment, without changing whether it is playing */
	public seek(timeUs: number): void {
		this.#currentUs = Math.min(timeUs, this.#endUs);
	}

	#tick = (nowMs: number): void => {
		this.#currentUs += Math.min(nowMs - this.#lastFrameMs, MAX_FRAME_MS) * 1000;
		this.#lastFrameMs = nowMs;

		if (this.#currentUs >= this.#endUs) {
			this.#currentUs = this.#endUs;
			this.pause();
		} else {
			this.#frame = requestAnimationFrame(this.#tick);
		}
	};
}
