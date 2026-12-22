package bewegung;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.util.ArrayList;

import javax.swing.JPanel;

// Teil der View: zeichnet das s-t-Diagramm
public class Diagramm extends JPanel {

	private static final long serialVersionUID = 1L;
	private static final int LINKS = 60;  // Rand in Pixel, Platz fuer Beschriftung
	private static final int RECHTS = 30;
	private static final int OBEN = 45;
	private static final int UNTEN = 45;

	private ArrayList<Double> zeiten = new ArrayList<>();
	private ArrayList<Double> wege = new ArrayList<>();
	private double maxZeit = 10; // Ende der t-Achse in s

	public Diagramm() {
		setBackground(Color.WHITE);
	}

	public void neuerPunkt(double t, double s) {
		zeiten.add(t);
		wege.add(s);
		// Achse verdoppeln, wenn der Platz nicht reicht
		while (t > maxZeit) {
			maxZeit = maxZeit * 2;
		}
		repaint();
	}

	public void loeschen() {
		zeiten.clear();
		wege.clear();
		maxZeit = 10;
		repaint();
	}

	// Sekunden in Pixel umrechnen
	private int xPixel(double t) {
		int breite = getWidth() - LINKS - RECHTS;
		return LINKS + (int) Math.round(t / maxZeit * breite);
	}

	// Meter in Pixel umrechnen, y waechst am Bildschirm nach unten
	private int yPixel(double s) {
		int hoehe = getHeight() - OBEN - UNTEN;
		return getHeight() - UNTEN - (int) Math.round(s / Model.STRECKE * hoehe);
	}

	@Override
	protected void paintComponent(Graphics g) {
		super.paintComponent(g);
		Graphics2D g2 = (Graphics2D) g;
		g2.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
		zeichneAchsen(g2);
		zeichneKurve(g2);
	}

	private void zeichneAchsen(Graphics2D g2) {
		g2.setFont(new Font("SansSerif", Font.PLAIN, 12));
		for (int i = 0; i <= 5; i++) {
			double t = maxZeit / 5 * i;
			double s = Model.STRECKE / 5 * i;

			g2.setColor(new Color(225, 229, 235));
			g2.drawLine(xPixel(t), yPixel(0), xPixel(t), yPixel(Model.STRECKE));
			g2.drawLine(xPixel(0), yPixel(s), xPixel(maxZeit), yPixel(s));

			g2.setColor(new Color(75, 85, 99));
			g2.drawString(String.format("%.0f", t), xPixel(t) - 5, yPixel(0) + 18);
			g2.drawString(String.format("%.0f", s), LINKS - 30, yPixel(s) + 4);
		}
		g2.drawLine(xPixel(0), yPixel(0), xPixel(maxZeit), yPixel(0));
		g2.drawLine(xPixel(0), yPixel(0), xPixel(0), yPixel(Model.STRECKE));
		g2.drawString("s in m", LINKS - 45, OBEN - 15);
		g2.drawString("t in s", getWidth() - RECHTS - 30, getHeight() - 8);

		g2.setColor(new Color(31, 41, 55));
		g2.setFont(new Font("SansSerif", Font.BOLD, 14));
		g2.drawString("s-t-Diagramm", getWidth() / 2 - 45, 22);
	}

	private void zeichneKurve(Graphics2D g2) {
		if (zeiten.isEmpty()) {
			return;
		}
		g2.setColor(new Color(42, 120, 214));
		g2.setStroke(new BasicStroke(2));
		// Immer zwei Punkte mit einer Linie verbinden
		for (int i = 1; i < zeiten.size(); i++) {
			g2.drawLine(xPixel(zeiten.get(i - 1)), yPixel(wege.get(i - 1)), xPixel(zeiten.get(i)), yPixel(wege.get(i)));
		}
		// Dicker Punkt: hier ist das Auto jetzt
		int letzter = zeiten.size() - 1;
		g2.fillOval(xPixel(zeiten.get(letzter)) - 5, yPixel(wege.get(letzter)) - 5, 10, 10);
	}
}
