import '@fontsource-variable/inter/wght.css';
import '@fontsource/jetbrains-mono/500.css';
import '@fontsource/jetbrains-mono/700.css';
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from './App';
import { connectEngine } from './bridge/engine';
import { createJuceBridge } from './bridge/juceBridge';
import './index.css';

connectEngine(createJuceBridge());

const rootElement = document.getElementById('root');
if (rootElement === null) throw new Error('Missing #root element');

createRoot(rootElement).render(
  <StrictMode>
    <App />
  </StrictMode>,
);
