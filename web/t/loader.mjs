import { registerHooks } from 'node:module';

registerHooks({
  resolve(specifier, context, nextResolve) {
    if (specifier.startsWith('/assets')) {
      return {
        url: new URL('/home/somi/git/somi/web' + specifier, import.meta.url).href,
        format: 'module',
        shortCircuit: true
      };
    }
    return nextResolve(specifier, context, nextResolve);
  },
});
