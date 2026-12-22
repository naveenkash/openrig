// A dialog over the whole window: Escape or a click outside closes it,
// focus starts on the first field and stays inside while it's open.
import { btnClass, iconBtnClass, modalMessageClass } from '../ui/classes';
import { useEffect, useRef, type ReactNode } from 'react';
import { createPortal } from 'react-dom';
import { CloseIcon } from '../views/icons';

export function Modal({
  title,
  onClose,
  children,
  footer,
  width = 440,
}: {
  title: string;
  onClose: () => void;
  children: ReactNode;
  footer: ReactNode;
  width?: number;
}) {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const previous = document.activeElement as HTMLElement | null;
    const first = ref.current?.querySelector<HTMLElement>('input, textarea, select, button:not(.modal__close)');
    first?.focus();
    if (first instanceof HTMLInputElement) first.select();
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.stopPropagation();
        onClose();
      }
      if (e.key !== 'Tab' || !ref.current) return;
      const focusable = [...ref.current.querySelectorAll<HTMLElement>('input, textarea, select, button:not(:disabled)')];
      const [head, tail] = [focusable[0], focusable.at(-1)];
      if (e.shiftKey && document.activeElement === head) {
        e.preventDefault();
        tail?.focus();
      } else if (!e.shiftKey && document.activeElement === tail) {
        e.preventDefault();
        head?.focus();
      }
    };
    window.addEventListener('keydown', onKey, true);
    return () => {
      window.removeEventListener('keydown', onKey, true);
      previous?.focus?.();
    };
  }, [onClose]);

  return createPortal(
    <div
      className="modal-backdrop fixed inset-0 z-200 grid place-items-center p-20 bg-[rgba(4,4,6,0.6)] [backdrop-filter:blur(3px)] [animation:fade-in_0.15s_ease-out]"
      onPointerDown={(e) => e.target === e.currentTarget && onClose()}
    >
      <div
        className="max-w-full max-h-full flex flex-col rounded-[10px] overflow-hidden [background:linear-gradient(#202227,#18191d)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.07),0_28px_70px_rgba(0,0,0,0.75)] [animation:rise-in_0.2s_var(--ease-out)]"
        ref={ref}
        role="dialog"
        aria-modal="true"
        aria-label={title}
        style={{ width }}
      >
        <header className="[background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))] flex items-center h-40 py-0 pr-8 pl-16 [border-bottom:1px_solid_#000] [box-shadow:var(--bevel)]">
          <h2 className="m-0 flex-1 font-display font-bold text-[16px] tracking-[0.08em] uppercase">{title}</h2>
          <button type="button" className={`${iconBtnClass} modal__close`} aria-label="Close" title="Close (Esc)" onClick={onClose}>
            <CloseIcon />
          </button>
        </header>
        <div className="p-16 overflow-y-auto">{children}</div>
        <footer className="flex items-center justify-end gap-8 py-12 px-16 [border-top:1px_solid_#000] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.04)] bg-[rgba(0,0,0,0.15)]">
          {footer}
        </footer>
      </div>
    </div>,
    document.body,
  );
}

// "Delete this preset?" and the like.
export function Confirm({
  title,
  message,
  confirmLabel,
  danger,
  onConfirm,
  onClose,
}: {
  title: string;
  message: ReactNode;
  confirmLabel: string;
  danger?: boolean;
  onConfirm: () => void;
  onClose: () => void;
}) {
  return (
    <Modal
      title={title}
      onClose={onClose}
      width={380}
      footer={
        <>
          <button type="button" className={btnClass} onClick={onClose}>
            Cancel
          </button>
          <button
            type="button"
            className={`${btnClass} ${danger ? 'is-danger' : 'is-accent'}`}
            onClick={() => {
              onConfirm();
              onClose();
            }}
          >
            {confirmLabel}
          </button>
        </>
      }
    >
      <p className={modalMessageClass}>{message}</p>
    </Modal>
  );
}
