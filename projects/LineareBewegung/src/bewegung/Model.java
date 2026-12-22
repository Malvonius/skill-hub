package bewegung;

// Model: rechnet nur, kennt kein Fenster
public class Model {

	public static final double STRECKE = 100; // Meter

	private double v0; // Startgeschwindigkeit in m/s
	private double a;  // Beschleunigung in m/s^2
	private double t;  // Zeit in s
	private boolean fertig;

	// Neue Fahrt, beginnt bei t = 0
	public void neueFahrt(double v0, double a) {
		this.v0 = v0;
		this.a = a;
		t = 0;
		fertig = false;
	}

	// Zeit um dt Sekunden weiter
	public void weiter(double dt) {
		t = t + dt;
		double weg = berechneWeg();
		// Ende: Ziel erreicht oder rueckwaerts ueber den Start
		if (weg >= STRECKE || weg < 0) {
			fertig = true;
		}
	}

	// s = v0 * t + a / 2 * t^2
	private double berechneWeg() {
		return v0 * t + a / 2 * t * t;
	}

	// Weg bleibt immer zwischen 0 und STRECKE
	public double getWeg() {
		return Math.max(0, Math.min(STRECKE, berechneWeg()));
	}

	// v = v0 + a * t
	public double getGeschwindigkeit() {
		return v0 + a * t;
	}

	public double getZeit() {
		return t;
	}

	public boolean isFertig() {
		return fertig;
	}
}
