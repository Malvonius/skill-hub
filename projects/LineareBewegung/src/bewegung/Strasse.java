package bewegung;

import java.awt.Color;
import java.awt.Font;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.RenderingHints;

import javax.swing.JPanel;

// Teil der View: zeichnet Strasse und Auto
public class Strasse extends JPanel {

	private static final long serialVersionUID = 1L;
	private static final int RAND = 50;      // Pixel, hier ist 0 m
	private static final int STRASSE_Y = 60; // Oberkante der Strasse

	private double weg; // Position vom Auto in m

	public Strasse() {
		setBackground(Color.WHITE);
	}

	public void setWeg(double weg) {
		this.weg = weg;
		repaint();
	}

	// Meter in Pixel umrechnen
	private int xPixel(double meter) {
		return RAND + (int) Math.round(meter / Model.STRECKE * (getWidth() - 2 * RAND));
	}

	@Override
	protected void paintComponent(Graphics g) {
		super.paintComponent(g);
		Graphics2D g2 = (Graphics2D) g;
		g2.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);

		g2.setColor(new Color(75, 85, 99));
		g2.fillRect(10, STRASSE_Y, getWidth() - 20, 16);

		// Weisse Striche in der Mitte
		g2.setColor(Color.WHITE);
		for (int x = 20; x < getWidth() - 30; x = x + 30) {
			g2.fillRect(x, STRASSE_Y + 7, 15, 2);
		}

		// Beschriftung alle 25 m
		g2.setColor(new Color(75, 85, 99));
		g2.setFont(new Font("SansSerif", Font.PLAIN, 12));
		for (int m = 0; m <= Model.STRECKE; m = m + 25) {
			g2.drawLine(xPixel(m), STRASSE_Y + 16, xPixel(m), STRASSE_Y + 21);
			g2.drawString(m + " m", xPixel(m) - 12, STRASSE_Y + 35);
		}

		zeichneAuto(g2, xPixel(weg));
	}

	// x ist die Mitte vom Auto
	private void zeichneAuto(Graphics2D g2, int x) {
		g2.setColor(new Color(200, 40, 40));
		g2.fillRoundRect(x - 17, STRASSE_Y - 38, 32, 22, 12, 12); // Dach
		g2.fillRoundRect(x - 30, STRASSE_Y - 25, 60, 18, 10, 10); // Karosserie

		g2.setColor(new Color(205, 230, 245));
		g2.fillRect(x - 12, STRASSE_Y - 34, 10, 9); // Fenster
		g2.fillRect(x + 1, STRASSE_Y - 34, 10, 9);

		g2.setColor(new Color(31, 41, 55));
		g2.fillOval(x - 23, STRASSE_Y - 14, 14, 14); // Raeder
		g2.fillOval(x + 9, STRASSE_Y - 14, 14, 14);
	}
}
