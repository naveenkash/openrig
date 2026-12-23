// What every page needs before anything is drawn: the fonts, the styles and the textures.
import { installTextures } from './gear/textures';
import '@fontsource/inter/latin-400.css';
import '@fontsource/inter/latin-600.css';
import '@fontsource/inter/latin-700.css';
import '@fontsource/barlow-condensed/latin-600.css';
import '@fontsource/barlow-condensed/latin-700.css';
import '@fontsource/barlow-condensed/latin-800.css';
import '@fontsource/yellowtail/latin-400.css';
import './styles.css';
import './tailwind.css';

installTextures();
