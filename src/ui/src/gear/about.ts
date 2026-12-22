// What a tooltip says about a piece of gear: its description, and the real
// product its circuit follows. That name is another company's trademark, so
// it is always introduced as what the model is based on.
export interface Described {
  name: string;
  description?: string;
  basedOn?: string;
}

export function aboutGear({ name, description, basedOn }: Described): string {
  const text = description || name;
  return basedOn ? `${text}${/[.!?]$/.test(text) ? '' : '.'} Based on: ${basedOn}.` : text;
}

// Whether a search finds it: by its own name, its description, or what it's based on.
export function matchesSearch(gear: Described & { group?: string }, query: string): boolean {
  return `${gear.name} ${gear.group ?? ''} ${gear.description ?? ''} ${gear.basedOn ?? ''}`.toLowerCase().includes(query.trim().toLowerCase());
}
