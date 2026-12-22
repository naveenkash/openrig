// Draws its children scaled down to fit a box, as a picture: the children
// keep their own layout and are only shrunk, and nothing in them can be
// clicked or focused.
import { useLayoutEffect, useRef, useState, type ReactNode } from 'react';

interface Fitted {
  scale: number;
  width: number;
  height: number;
}

export function FitInside({ width, height, className, children }: { width: number; height: number; className?: string; children: ReactNode }) {
  const content = useRef<HTMLDivElement>(null);
  const [fitted, setFitted] = useState<Fitted | null>(null);
  useLayoutEffect(() => {
    const el = content.current;
    if (!el) return;
    const fit = () => {
      // Layout size, which the transform does not change.
      const w = el.offsetWidth;
      const h = el.offsetHeight;
      if (!w || !h) return;
      const scale = Math.min(width / w, height / h, 1);
      setFitted((was) => (was && was.scale === scale && was.width === w * scale ? was : { scale, width: w * scale, height: h * scale }));
    };
    fit();
    const resized = new ResizeObserver(fit);
    resized.observe(el);
    return () => resized.disconnect();
  }, [width, height]);
  return (
    <span
      className={`fit${className ? ` ${className}` : ''}`}
      style={fitted ? { width: fitted.width, height: fitted.height } : { width, height, visibility: 'hidden' }}
    >
      <div ref={content} className="fit__content" inert style={{ transform: `scale(${fitted?.scale ?? 1})` }}>
        {children}
      </div>
    </span>
  );
}
