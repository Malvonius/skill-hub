package bewegung;

import java.awt.EventQueue;

import javax.swing.Timer;

// Controller: verbindet Model und View, hier startet das Programm
public class Controller {

	private Model model;
	private View view;
	private Timer timer;
	private long letzteZeit; // in Nanosekunden

	public Controller(Model model, View view) {
		this.model = model;
		this.view = view;

		// Ruft alle 20 ms die Methode tick() auf
		timer = new Timer(20, e -> tick());

		view.addStartListener(e -> start());
		view.addStoppListener(e -> timer.stop());
		view.addResetListener(e -> reset());

		reset();
	}

	private void start() {
		if (timer.isRunning() || model.isFertig()) {
			return;
		}
		// Nur am Anfang Werte lesen, nach Stopp geht die Fahrt weiter
		if (model.getZeit() == 0) {
			double v0 = view.getGeschwindigkeit();
			double a = view.getBeschleunigung();
			if (v0 == 0 && a <= 0) {
				view.zeigeMeldung("Das Auto steht. Bitte v0 oder a groesser als 0 machen.");
				return;
			}
			model.neueFahrt(v0, a);
			view.setEingabeAktiv(false);
		}
		letzteZeit = System.nanoTime();
		timer.start();
	}

	private void tick() {
		// Echte Zeit messen, weil der Timer nicht ganz genau ist
		long jetzt = System.nanoTime();
		model.weiter((jetzt - letzteZeit) / 1_000_000_000.0);
		letzteZeit = jetzt;

		if (model.isFertig()) {
			timer.stop();
		}
		aktualisiereView();
	}

	private void reset() {
		timer.stop();
		model.neueFahrt(0, 0);
		view.setEingabeAktiv(true);
		view.loescheDiagramm();
		aktualisiereView();
	}

	private void aktualisiereView() {
		view.zeige(model.getZeit(), model.getWeg(), model.getGeschwindigkeit());
	}

	public static void main(String[] args) {
		EventQueue.invokeLater(() -> {
			View view = new View();
			new Controller(new Model(), view);
			view.setVisible(true);
		});
	}
}
