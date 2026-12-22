package bewegung;

import java.awt.Color;
import java.awt.Font;
import java.awt.event.ActionListener;

import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JPanel;
import javax.swing.JSpinner;
import javax.swing.SpinnerNumberModel;
import javax.swing.SwingConstants;
import javax.swing.border.EmptyBorder;
import javax.swing.border.LineBorder;

// View: zeigt nur an, rechnet keine Physik (mit WindowBuilder bearbeitbar)
public class View extends JFrame {

	private static final long serialVersionUID = 1L;

	private JPanel contentPane;
	private JSpinner spGeschwindigkeit;
	private JSpinner spBeschleunigung;
	private JButton btnStart;
	private JButton btnStopp;
	private JButton btnReset;
	private JLabel lblZeit;
	private JLabel lblWeg;
	private JLabel lblTempo;
	private Strasse strasse;
	private Diagramm diagramm;

	public View() {
		setTitle("Lineare Bewegung");
		setResizable(false);
		setDefaultCloseOperation(JFrame.EXIT_ON_CLOSE);
		setBounds(100, 50, 760, 625);
		contentPane = new JPanel();
		contentPane.setBackground(new Color(240, 243, 247));
		contentPane.setBorder(new EmptyBorder(5, 5, 5, 5));
		setContentPane(contentPane);
		contentPane.setLayout(null);

		JLabel lblTitel = new JLabel("Lineare Bewegung");
		lblTitel.setForeground(new Color(31, 41, 55));
		lblTitel.setFont(new Font("SansSerif", Font.BOLD, 24));
		lblTitel.setBounds(25, 12, 400, 32);
		contentPane.add(lblTitel);

		// Eingabe
		JPanel eingabe = new JPanel();
		eingabe.setBackground(Color.WHITE);
		eingabe.setBorder(new LineBorder(new Color(210, 215, 223)));
		eingabe.setBounds(25, 55, 695, 75);
		eingabe.setLayout(null);
		contentPane.add(eingabe);

		JLabel lblGeschwindigkeit = new JLabel("Geschwindigkeit v0 (m/s)");
		lblGeschwindigkeit.setFont(new Font("SansSerif", Font.PLAIN, 13));
		lblGeschwindigkeit.setBounds(15, 10, 180, 25);
		eingabe.add(lblGeschwindigkeit);

		// Startwert, Minimum, Maximum, Schritt
		spGeschwindigkeit = new JSpinner();
		spGeschwindigkeit.setModel(new SpinnerNumberModel(10.0, 0.0, 50.0, 1.0));
		spGeschwindigkeit.setBounds(205, 10, 75, 25);
		eingabe.add(spGeschwindigkeit);

		JLabel lblBeschleunigung = new JLabel("Beschleunigung a (m/s^2)");
		lblBeschleunigung.setFont(new Font("SansSerif", Font.PLAIN, 13));
		lblBeschleunigung.setBounds(15, 40, 180, 25);
		eingabe.add(lblBeschleunigung);

		spBeschleunigung = new JSpinner();
		spBeschleunigung.setModel(new SpinnerNumberModel(0.0, -10.0, 10.0, 0.5));
		spBeschleunigung.setBounds(205, 40, 75, 25);
		eingabe.add(spBeschleunigung);

		btnStart = new JButton("Start");
		btnStart.setFont(new Font("SansSerif", Font.BOLD, 14));
		btnStart.setForeground(Color.WHITE);
		btnStart.setBackground(new Color(27, 127, 75));
		btnStart.setOpaque(true);
		btnStart.setBorderPainted(false);
		btnStart.setBounds(325, 17, 110, 40);
		eingabe.add(btnStart);

		btnStopp = new JButton("Stopp");
		btnStopp.setFont(new Font("SansSerif", Font.BOLD, 14));
		btnStopp.setForeground(Color.WHITE);
		btnStopp.setBackground(new Color(179, 38, 30));
		btnStopp.setOpaque(true);
		btnStopp.setBorderPainted(false);
		btnStopp.setBounds(447, 17, 110, 40);
		eingabe.add(btnStopp);

		btnReset = new JButton("Reset");
		btnReset.setFont(new Font("SansSerif", Font.BOLD, 14));
		btnReset.setForeground(Color.WHITE);
		btnReset.setBackground(new Color(75, 85, 99));
		btnReset.setOpaque(true);
		btnReset.setBorderPainted(false);
		btnReset.setBounds(569, 17, 110, 40);
		eingabe.add(btnReset);

		// Strasse mit Auto
		strasse = new Strasse();
		strasse.setBorder(new LineBorder(new Color(210, 215, 223)));
		strasse.setBounds(25, 140, 695, 105);
		contentPane.add(strasse);

		// Messwerte
		lblZeit = new JLabel("");
		lblZeit.setHorizontalAlignment(SwingConstants.CENTER);
		lblZeit.setFont(new Font("SansSerif", Font.BOLD, 18));
		lblZeit.setOpaque(true);
		lblZeit.setBackground(Color.WHITE);
		lblZeit.setBorder(new LineBorder(new Color(210, 215, 223)));
		lblZeit.setBounds(25, 255, 225, 45);
		contentPane.add(lblZeit);

		lblWeg = new JLabel("");
		lblWeg.setHorizontalAlignment(SwingConstants.CENTER);
		lblWeg.setFont(new Font("SansSerif", Font.BOLD, 18));
		lblWeg.setOpaque(true);
		lblWeg.setBackground(Color.WHITE);
		lblWeg.setBorder(new LineBorder(new Color(210, 215, 223)));
		lblWeg.setBounds(260, 255, 225, 45);
		contentPane.add(lblWeg);

		lblTempo = new JLabel("");
		lblTempo.setHorizontalAlignment(SwingConstants.CENTER);
		lblTempo.setFont(new Font("SansSerif", Font.BOLD, 18));
		lblTempo.setOpaque(true);
		lblTempo.setBackground(Color.WHITE);
		lblTempo.setBorder(new LineBorder(new Color(210, 215, 223)));
		lblTempo.setBounds(495, 255, 225, 45);
		contentPane.add(lblTempo);

		diagramm = new Diagramm();
		diagramm.setBorder(new LineBorder(new Color(210, 215, 223)));
		diagramm.setBounds(25, 310, 695, 260);
		contentPane.add(diagramm);
	}

	// Auto, Messwerte und Diagramm aktualisieren
	public void zeige(double t, double s, double v) {
		strasse.setWeg(s);
		diagramm.neuerPunkt(t, s);
		lblZeit.setText(String.format("t = %.2f s", t));
		lblWeg.setText(String.format("s = %.2f m", s));
		lblTempo.setText(String.format("v = %.2f m/s", v));
	}

	public void loescheDiagramm() {
		diagramm.loeschen();
	}

	public void zeigeMeldung(String text) {
		JOptionPane.showMessageDialog(this, text);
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
