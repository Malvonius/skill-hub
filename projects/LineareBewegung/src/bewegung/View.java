package bewegung;

import java.awt.Color;
import java.awt.event.ActionListener;

import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JSpinner;
import javax.swing.SpinnerNumberModel;
import javax.swing.border.EmptyBorder;

// View: zeigt nur an, rechnet keine Physik (mit WindowBuilder bearbeitbar)
public class View extends JFrame {

	private static final long serialVersionUID = 1L;
	private static final int START_X = 40;         // Pixel, hier ist 0 m
	private static final int PIXEL_PRO_METER = 6;

	private JPanel contentPane;
	private JSpinner spGeschwindigkeit;
	private JSpinner spBeschleunigung;
	private JButton btnStart;
	private JButton btnStopp;
	private JButton btnReset;
	private JLabel lblAuto;
	private JLabel lblWerte;

	public View() {
		setTitle("Lineare Bewegung");
		setResizable(false);
		setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
		setBounds(100, 100, 700, 300);
		contentPane = new JPanel();
		contentPane.setBorder(new EmptyBorder(5, 5, 5, 5));
		setContentPane(contentPane);
		contentPane.setLayout(null);

		JLabel lblGeschwindigkeit = new JLabel("Geschwindigkeit v0 (m/s):");
		lblGeschwindigkeit.setBounds(40, 20, 190, 25);
		contentPane.add(lblGeschwindigkeit);

		// Startwert, Minimum, Maximum, Schritt
		spGeschwindigkeit = new JSpinner();
		spGeschwindigkeit.setModel(new SpinnerNumberModel(10.0, 0.0, 50.0, 1.0));
		spGeschwindigkeit.setBounds(240, 20, 70, 25);
		contentPane.add(spGeschwindigkeit);

		JLabel lblBeschleunigung = new JLabel("Beschleunigung a (m/s^2):");
		lblBeschleunigung.setBounds(40, 55, 190, 25);
		contentPane.add(lblBeschleunigung);

		spBeschleunigung = new JSpinner();
		spBeschleunigung.setModel(new SpinnerNumberModel(0.0, -10.0, 10.0, 0.5));
		spBeschleunigung.setBounds(240, 55, 70, 25);
		contentPane.add(spBeschleunigung);

		btnStart = new JButton("Start");
		btnStart.setBounds(350, 20, 90, 60);
		contentPane.add(btnStart);

		btnStopp = new JButton("Stopp");
		btnStopp.setBounds(450, 20, 90, 60);
		contentPane.add(btnStopp);

		btnReset = new JButton("Reset");
		btnReset.setBounds(550, 20, 90, 60);
		contentPane.add(btnReset);

		lblAuto = new JLabel("");
		lblAuto.setOpaque(true);
		lblAuto.setBackground(Color.RED);
		lblAuto.setBounds(20, 130, 40, 20);
		contentPane.add(lblAuto);

		JPanel strasse = new JPanel();
		strasse.setBackground(Color.DARK_GRAY);
		strasse.setBounds(40, 150, 600, 5);
		contentPane.add(strasse);

		JLabel lblAnfang = new JLabel("0 m");
		lblAnfang.setBounds(30, 160, 60, 20);
		contentPane.add(lblAnfang);

		JLabel lblMitte = new JLabel("50 m");
		lblMitte.setBounds(325, 160, 60, 20);
		contentPane.add(lblMitte);

		JLabel lblZiel = new JLabel("100 m");
		lblZiel.setBounds(620, 160, 60, 20);
		contentPane.add(lblZiel);

		lblWerte = new JLabel("");
		lblWerte.setBounds(40, 205, 600, 25);
		contentPane.add(lblWerte);
	}

	// Auto verschieben und Werte anzeigen
	public void zeige(double t, double s, double v) {
		int mitte = START_X + (int) Math.round(s * PIXEL_PRO_METER);
		lblAuto.setLocation(mitte - lblAuto.getWidth() / 2, lblAuto.getY());
		lblWerte.setText(String.format("Zeit t = %.2f s     Weg s = %.2f m     Geschwindigkeit v = %.2f m/s", t, s, v));
	}

	public double getGeschwindigkeit() {
		return (double) spGeschwindigkeit.getValue();
	}

	public double getBeschleunigung() {
		return (double) spBeschleunigung.getValue();
	}

	// Eingabe nur vor der Fahrt erlaubt
	public void setEingabeAktiv(boolean aktiv) {
		spGeschwindigkeit.setEnabled(aktiv);
		spBeschleunigung.setEnabled(aktiv);
	}

	public void addStartListener(ActionListener l) {
		btnStart.addActionListener(l);
	}

	public void addStoppListener(ActionListener l) {
		btnStopp.addActionListener(l);
	}

	public void addResetListener(ActionListener l) {
		btnReset.addActionListener(l);
	}
}
