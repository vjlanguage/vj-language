import { Button } from "./components/ui/button";
import { useState } from "react";
import { useTranslation } from "react-i18next";
import { Moon, Sun } from "lucide-react";

const stars = Array.from({ length: 52 }, (_, i) => (
  <circle key={i} cx={(i * 137) % 720} cy={(i * i * 17) % 205} r={i % 4 === 0 ? 1.8 : .9} />
));
const ripples = Array.from({ length: 52 }, (_, i) => {
  const width = 5 + (i * 23) % 64;
  return <path key={i} d={`M${(i * 131) % 720} ${302 + (i * 59) % 155}h${width}`} />;
});

export default function Landscape() {
  const { t } = useTranslation();
  const [night, setNight] = useState(false);
  return <Button type="button" variant="ghost" className="reader-landscape" aria-pressed={night}
    aria-label={t("nightLandscape")} onClick={() => setNight(!night)}
    onPointerMove={event => {
      if (event.pointerType !== "mouse") return;
      const rect = event.currentTarget.getBoundingClientRect();
      event.currentTarget.style.setProperty("--drift", `${((event.clientX - rect.left) / rect.width - .5) * 24}px`);
    }}
    onPointerLeave={event => event.currentTarget.style.removeProperty("--drift")}>
    <svg className="size-full" viewBox="0 0 720 480" aria-hidden="true" preserveAspectRatio="xMidYMid slice">
      <defs>
        <linearGradient id="sky" x2="0" y2="1">
          <stop stopColor="var(--sky)" />
          <stop offset=".68" stopColor="var(--horizon)" />
        </linearGradient>
        <linearGradient id="lake" x2="0" y2="1">
          <stop stopColor="var(--horizon)" />
          <stop offset="1" stopColor="var(--water)" />
        </linearGradient>
        <path id="pine" d="M0 0l-5 18 3-2-8 19 5-3-10 18 8-4-12 21 8-4-13 20 20-4v14h8V79l20 4-13-20 8 4-12-21 8 4-10-18 5 3-8-19 3 2Z" />
        <path id="gull" d="M0 0q10-2 14 5q4-10 15-11q-10 5-14 15Q9 2 0 0" />
      </defs>
      <rect width="720" height="480" fill="url(#sky)" />
      <g className="reader-stars" fill="#fff">{stars}</g>
      <g className="reader-sun" fill="var(--sun)">
        <circle cx="452" cy="172" r="132" opacity=".09" />
        <circle cx="452" cy="172" r="106" opacity=".19" />
        <circle cx="452" cy="172" r="79" />
        <g fill="none" stroke="currentColor" opacity=".3"><circle cx="452" cy="172" r="151" /></g>
      </g>
      <g className="reader-clouds" fill="#fff" opacity=".55">
        <path d="M-50 104q87 0 113-19t72 1q24 4 42 1t58 9l81 8Z" />
        <path d="M370 150l110-8q43-28 96-13t81 9l118 12Z" />
      </g>
      <g fill="var(--far)" className="reader-ridge">
        <path d="M-40 302V160l80-18 65 56 36-27 59 33 96-83 25 26 12-5 51 48 32-10 68 45 75-74 23 19 43-40 145 76v96Z" />
        <path fill="var(--horizon)" d="M210 195l86-74 25 26 12-5 44 42-48-22-4 7-36-26-29 31 4-13Z" />
      </g>
      <path fill="var(--hill)" d="M0 145q120 22 209 92t173 29l86-33 37 3 89-49 126-24v134H0Z" />
      <path fill="var(--water)" d="M0 226q65-10 152 15l146 54H0Zm720-38q-76 13-169 70l-111 37h280Z" />
      <path fill="url(#lake)" d="M0 293h720v187H0Z" />
      <path fill="var(--sun)" opacity=".65" d="M411 293h79l-23 5 35 3-70 6 42 3-28 6 49 7-89 4 51 4-69 5 123 4-81 5 26 6-51 3 73 9-42 5 18 6-69 5 95 11-61 3 30 6-60 3 101 4-71 6 30 6-17 10 20 6-36 16 6-24-29-4 20-10-28-13 26-14-12-23 21-13-14-16 25-20-17-8 18-9Z" />
      <g className="reader-ripples" stroke="#fff" strokeWidth="2" strokeLinecap="round" opacity=".5">{ripples}</g>
      <g fill="var(--near)" className="reader-bank">
        <path d="M-35 240q100 22 121 46l86 9 78 36-285 7Zm790-27-90 38-28 31-111 19h229Z" />
        {Array.from({ length: 32 }, (_, i) => {
          const side = i % 2;
          const x = side ? 730 - i * 4.8 : i * 6;
          const y = side ? 269 + i : 278 + i * 1.5;
          const scale = (.35 + (31 - i) * .032) * (.6 + (i * 7 % 11) * .06);
          return <use key={i} href="#pine" transform={`translate(${x} ${y - 86 * scale}) scale(${scale})`} />;
        })}
        <path d="M755 347q-72 10-113 60l-64 11-52 35-103 27h332ZM-35 367l159 74 177 39H-35Z" />
        <use href="#pine" transform="translate(672 129) scale(3.3)" />
        <use href="#pine" transform="translate(608 255) scale(2)" />
        <use href="#pine" transform="translate(65 230) scale(2.4)" />
        <use href="#pine" transform="translate(123 339) scale(1.35)" />
      </g>
      <g className="reader-birds" fill="var(--near)">
        <use href="#gull" x="188" y="125" />
        <use href="#gull" x="241" y="92" />
        <use href="#gull" x="287" y="76" />
      </g>
      <g className="reader-boat">
        <path d="M289 392h87l-17 13h-57Z" fill="#132e3c" />
        <path d="M332 310v82" stroke="#132e3c" strokeWidth="3" />
        <path d="M328 317q-29 29-34 68h34Z" fill="#fff8e9" />
        <path d="M336 331v54h35Z" fill="#ff684d" />
        <path d="M333 310v12l22-6Z" fill="#ef503f" />
        <path d="M282 409h94m-78 6h43" stroke="#fff" strokeWidth="2" />
      </g>
    </svg>
    <span aria-hidden="true">{night ? <Sun size={21} /> : <Moon size={21} />}</span>
  </Button>;
}
