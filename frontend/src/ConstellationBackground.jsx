// src/components/ConstellationBackground.jsx
import React, { useEffect, useRef } from 'react';

function ConstellationBackground() {
  const canvasRef = useRef(null);

  useEffect(() => {
    const canvas = canvasRef.current;
    const ctx = canvas.getContext('2d');
    let animationFrameId;

    function resize() {
      const fullHeight = Math.max(
        document.body.scrollHeight,
        document.body.offsetHeight,
        document.documentElement.clientHeight,
        document.documentElement.scrollHeight,
        document.documentElement.offsetHeight
      );
      canvas.width = window.innerWidth;
      canvas.height = fullHeight;
    }

    window.addEventListener('resize', resize);
    resize();

    const pointsCount = 150;
    const points = [];

    class Point {
      constructor() {
        this.x = Math.random() * canvas.width;
        this.y = Math.random() * canvas.height;
        this.vx = (Math.random() - 0.5) * 0.4;
        this.vy = (Math.random() - 0.5) * 0.4;
        this.radius = 1.5;
      }
      move() {
        this.x += this.vx;
        this.y += this.vy;

        if (this.x < 0 || this.x > canvas.width) this.vx *= -1;
        if (this.y < 0 || this.y > canvas.height) this.vy *= -1;
      }
      draw() {
        ctx.beginPath();
        ctx.arc(this.x, this.y, this.radius, 0, Math.PI * 2);
        ctx.fillStyle = 'rgb(255, 255, 255)';
        ctx.fill();
      }
    }

    for (let i = 0; i < pointsCount; i++) {
      points.push(new Point());
    }

    function connectPoints() {
      const maxDistance = 120;
      for (let i = 0; i < points.length; i++) {
        for (let j = i + 1; j < points.length; j++) {
          let dx = points[i].x - points[j].x;
          let dy = points[i].y - points[j].y;
          let dist = Math.sqrt(dx * dx + dy * dy);
          if (dist < maxDistance) {
            let alpha = 1 - dist / maxDistance;
            ctx.strokeStyle = `rgba(255, 255, 255, ${alpha * 0.3})`;
            ctx.lineWidth = 1;
            ctx.beginPath();
            ctx.moveTo(points[i].x, points[i].y);
            ctx.lineTo(points[j].x, points[j].y);
            ctx.stroke();
          }
        }
      }
    }

    function animate() {
      ctx.clearRect(0, 0, canvas.width, canvas.height);
      points.forEach((p) => {
        p.move();
        p.draw();
      });
      connectPoints();
      animationFrameId = requestAnimationFrame(animate);
    }

    animate();

    // CLEANUP: This runs if the component disappears to prevent memory leaks
    return () => {
      window.removeEventListener('resize', resize);
      cancelAnimationFrame(animationFrameId);
    };
  }, []); // Empty dependency array means this runs exactly once on mount

  return (
    <canvas
      ref={canvasRef}
      id="strings"
      style={{
        position: 'fixed',
        top: 0,
        left: 0,
        zIndex: -1, // Pushes it completely behind your UI buttons/cards
        pointerEvents: 'none' // Allows clicking on things on top of it
      }}
    />
  );
}

export default ConstellationBackground;