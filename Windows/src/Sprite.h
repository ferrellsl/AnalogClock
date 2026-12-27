/*
 * Sprite.h
 *
 *  Created on: 2010-08-16
 *      Author: Michael Yagudaev
 *      Copyright: yagudaev.com
 *      version: $0.2.0$
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License Version 3 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 */

#ifndef SPRITE_H_
#define SPRITE_H_

#include <GL/glut.h>
#include <string>
#include <vector>

/**
 * A picture on the dial.
 *
 * Places and sizes are in the dial's own units, with (0, 0) at the center of
 * the dial, x to the right and y up. How many pixels a unit takes depends on
 * the window: whenever that changes, prepare() makes a new texture from the
 * original picture, reduced or enlarged to exactly the size it is seen at.
 * That is what keeps the clock sharp at every window size.
 */
class Sprite
{
public:
	/**
	 * @param filename a 32 bit .bmp file
	 * @param width, height the size of the picture on the dial
	 * @param frames how many pictures the file holds, one above the other
	 */
	Sprite(const std::string &filename, double width, double height, int frames = 1);
	virtual ~Sprite();

	/** Was the picture found and read? */
	bool isLoaded() const { return !pixels.empty(); }

	/**
	 * Makes the texture for this many pixels to a unit. Needs calling before
	 * the first draw() and again when the scale changes; the old texture is
	 * released, so it takes no more memory each time.
	 */
	void prepare(double pixelsPerUnit);

	virtual void draw();

	/** Where the center of the picture is on the dial. */
	void setPosition(double x, double y);

	/** For pictures that turn (hands): they get a finer texture. */
	void setTurns(bool turns);

	/** Degrees clockwise. */
	void setAngle(double degrees);

	/** Which of the pictures in the file to show, counted from 0 at the top. */
	void setFrame(int frame);

	/** The picture's colors are multiplied by this one. */
	void setTint(double red, double green, double blue);

	/** From 0 (not seen) to 1. */
	void setOpacity(double opacity);

private:
	Sprite(const Sprite &);
	Sprite &operator=(const Sprite &);

	bool isExtensionSupported(const char *extension) const;
	void release();

	std::vector<unsigned char> pixels;      // red, green, blue, alpha; bottom row first
	int imageWidth, imageHeight;    // of the whole file, in pixels
	int frames;
	double width, height;
	double x, y;
	double angle;
	bool turns;
	int frame;
	double red, green, blue, opacity;

	std::vector<GLuint> textures;   // one for each frame
	int textureWidth, textureHeight;
	double left, bottom, right, top;    // what the texture covers, from the picture's center
};

#endif /* SPRITE_H_ */
