# Mathematical model

## Units, interpretation and precision

Space is $\mathbb R^3$. Lengths are metres, phase offsets are cycles and the independent variable is light travel $s=ct$, with $c=299792458$ m/s. There are no walls, tiles, reflections, wrap rules or spatial indices tied to a domain size. The clock is slowed for interaction. The model is a scalar wave automaton with signed states. A negative state represents a trough. Electromagnetic energy density itself would be nonnegative. No claim of a quantum gravity theory or a solution to the Einstein equations is intended.

The GUI offers $\lambda_L=1.616\,10^{-35}$ m through $\lambda_H=8.8\,10^{26}$ m. Internally any positive input wavelength is accepted. The logarithmic slider has $u\in[0,1]$ and $\lambda_0=550\,10^{-9}$ m.

$$
\lambda(u)=
\begin{cases}
\lambda_0(\lambda_L/\lambda_0)^{1-2u}&u\le1/2\\
\lambda_0(\lambda_H/\lambda_0)^{2u-1}&u>1/2.
\end{cases}
$$

The input bridge carries binary64 values. Native geometry, dot products, clocks, superposition, gradient and curvature calculations use Boost cpp_bin_float with 155 decimal digits of working precision. A float64 camera direction or a rounded input wavelength cannot acquire additional measurement accuracy. Conversion preserves the supplied value. A 62-decade subtraction can consume roughly 62 digits. An oblique phase Hessian may introduce another large condition number. The implementation reduces cycles before the trigonometric call and keeps the full native birth anchors. Finite precision still limits the representable scale separation. Unbounded space denotes the absence of boundary conditions.

## Finite causal pulses

Let $o$ be the launch point, $n$ the unit aim, $s_0$ birth, $w=0.14$ m the default half-width, $L=0.42$ m, $d=x-o$, $r=|d|$ and

$$
q=r-(s-s_0)+w,\quad u=q/w,\quad
G=\frac{L}{\sqrt{L^2+r^2+3(r-n\cdot d)^2}}.
$$

The compact Gaussian envelope and signed packet field are

$$
W(u)=\max(0,1-u^2)^3 e^{-4.5u^2},\qquad
\Psi_p(x,s)=G W(u)\sum_i A_i\cos\left(2\pi\,\mathrm{red}\left(\phi_i+q/\lambda_i\right)\right).
$$

Here $\mathrm{red}(z)=z-\lfloor z+1/2\rfloor$. The cubic window gives a twice continuously differentiable boundary without Gaussian tails. There is exactly zero illumination until $s=s_0+r$ and after $s=s_0+r+2w$. The pulse travels radially in 3D, brightest along the requested axis. The singular source is regularized by $L$. Its support has finite thickness and far-field amplitude falls as $1/r$, giving finite integrated squared amplitude. A packet expires at $s_0+2w+L\sum |A_i|/\sqrt{10^{-5}}$, when even the squared envelope upper bound at the inner edge is negligible. This dispersion limit is independent of detector and wavelength.

### Causal retirement

A packet can leave the live set earlier. At the current observer position $E$, the inner shell radius $s-s_0-2w$ must clear both $|E-o|+0.021+0.018N_{cells}$ and every $|x_c-o|+a$. The first margin encloses the sensor in any orientation and budgets a maximum path correction for each core. The scheduler also checks possible later interference and scheduled downstream encounters. A later source whose leading edge is already entirely behind the inner shell cannot catch it at equal speed. An inconclusive bound keeps the packet alive. These rules apply to metric and ordinary packets regardless of spectrum. Escaped energy stays in the ledger. Later camera motion and new injections cannot recover a retired shell.

## Metric implosion and snap-back

Collapse is an instantaneous change of state at $x_c,s_c$. It consumes each contributing packet in its entirety. A cell is a point with a regularized metric core of radius $a=0.035$ m. Each packet is kept separately, including its original axis, tone vector, phase, launch amplitude, source identity, momentum, time and position. The core is a coordinate transform of those records, with no separate spatial array.

For packet $i$ the effective outer radius is $b_i=\max(2w_i,s_c-s_i)$ and $l_i=b_i-2w_i$. This includes the complete finite emission profile during launch. Let $V_i=4\pi(b_i^3-l_i^3)/3$ and $V_a=4\pi a^3/3$. The volume-coordinate compression sends $o_i+r\hat u$ to

$$
x_c + a\left(\frac{r^3-l_i^3}{b_i^3-l_i^3}\right)^{1/3}\hat u .
$$

The volume Jacobian is $V_a/V_i$. Parent::expand inverts this map inside the core. Cell::field sums the trapped contributions at the inverse coordinates with a compact cubic taper. At the singular point it uses the frozen parent values at the original interference coordinate. The elastic compression and release occur at the same event. Outside the regularized core, the residual disturbance is the traveling recoil. No stationary radiance is emitted.

### Compression action and energy

The model uses a positive quadratic energy budget $E_i=A_i^2$ at injection in model energy units. A negative trough has positive energy. The compression work is the integral of the packet energy density against the volume loss factor. Because that factor is constant for the map, no spatial quadrature is required.

$$
W_i=\int_{V_i}\rho_i(y)\max(0,1-V_a/V_i)\,d^3y
=E_i\max(0,1-V_a/V_i),\quad
S_{\rm collapse}=\frac{a}{c}\sum_i W_i.
$$

Let $f_i=W_i/E_i$, $W_* = 2(1-1/512)$ and $S_*=aW_*/c$. Divide logarithmic loss per collapse by $N=1000$.

$$
\ell_i = 1-(1-f_i/8)^{1/N},\qquad
(1-\ell_i)^N=1-f_i/8 .
$$

At constant compression, 1,000 cycles leave the same energy fraction as one cycle of the previous model before rounding. Actual cascade length also depends on external triggers, geometry, phase and threshold crossings. The recoil and trapped shares are

$$
E_R=\sum_i E_i\ell_i,\quad E_{i,\rm trapped}=E_i(1-\ell_i),\qquad
A_R=0.55\,S_{\rm collapse}/S_*,\quad
\lambda_R=550\,{\rm nm}\,S_{\rm collapse}/S_* .
$$

These calibration choices place the default two-unit collapse at 550 nm. The metric mode retains its action-based amplitude and wavelength. Its effective energy coupling is now $\eta=E_R/\sum_i W_i$ for nonzero work, giving $E_R=(\eta W_*\,550\,{\rm nm}/0.55^2) A_R^2/\lambda_R$. It uses the same causal finite window with isotropic gain $L/\sqrt{L^2+r^2}$, zero net momentum and phase 0 or 1/2 according to the collapse sign. Its leading edge is $|x-x_c|=s-s_c$.

The accounting unit is $2^{-2200}$ model energy units. Each radiated share is rounded down once to this unit and the trapped share is the exact integer remainder. Arbitrary-size integers maintain

$$
E_{\rm injected}=E_{\rm mobile}+E_{\rm stored}+E_{\rm recoil}+E_{\rm escaped}.
$$

Expired packets move their entire budget to escaped energy. Reset clears all accounts. This conserves model energy exactly. The signed field, interference cross terms and RGB display are not additional energy accounts. These coefficients describe an automaton, not a measured physical equation of state.

The total metric driver adds mobile fields, compressed core fields and recoil fields. $K=F/(1.30+|F|)$ sets scale $b=1+K/4$ in $d\ell^2=-c^2dt^2+b^2d\mathbf{x}^2$. At zero driver the metric is Minkowski.

## Collapse search

Require at least two distinct mobile packets with interior support. For either sign $\sigma$, seek maxima of $\sigma\sum_p\Psi_p$ reaching $T$. Store every participating packet, the signed extremum and freeze time. Erase those packets atomically.

For two subthreshold single tones sharing a launch point and wavelength, the radial propagation delay is common. For gains $a,b\in[0,1]$, $|aF+bG|$ is bounded by the maximum of $|F|,|G|,|F+G|$. Thus the first possible crossing occurs at the source. The solver bounds the two Gaussian amplitudes over each time interval and bounds the squared phasor magnitude $A^2+B^2+2AB\cos(\Delta\phi)$ at the four amplitude-box corners. It searches the earliest remaining interval first, checking endpoints, midpoint and a nearby carrier extremum at depth 31.

The general case uses outer-support BVHs, radial overlap, shell-intersection seeds and nearby crest and trough projections. For $|u|<1$, let $f=W\sum_i A_i\cos\theta_i$, $k_i=2\pi/\lambda_i$ and

$$
l=\partial_r\log W=\frac{-9u-6u/(1-u^2)}{w},\quad
l'=\frac{-9-6(1+u^2)/(1-u^2)^2}{w^2}.
$$

Then $f'=lf-W\sum_i k_i A_i\sin\theta_i$ and
$f''=(l^2+l')f-W\sum_i A_i(k_i^2\cos\theta_i+2lk_i\sin\theta_i)$.
For $e=d/r$, $\nabla f=f'e$ and $H_f=f''ee^T+f'(I-ee^T)/r$. Apply the product rule to $Gf$. At a common source the radial derivative is one-sided. Elsewhere use negative-Hessian LDLᵀ steps with gradient fallback, line search and 22 iterations per seed. General overlap probes use one sixth of the smaller pulse half-width and 28 time bisections on a qualifying interval. This finite search can miss narrow extrema, especially in mixed spectra.

## Stimulation and transport

Only a distinct incoming front can stimulate a cell. Contacts are evaluated at $s_0+|x_c-o|$. A cell rejects past fronts, parent lineages and its own recoil by emitter ID. A metric front travels through other cells without donating or duplicating its energy. Its arrival releases their stored components. Recoil is a separate metric mode, so it is not counted as an extra electromagnetic parent for threshold tests.

At a hit the cell is erased. Each parent is restored as its own packet at $x_c$, with launch gain $\sqrt{E_{i,\rm trapped}/E_i}$ applied to its original amplitude. Axes, wavelengths, momentum vectors and identities are preserved. To keep the relative timing of parents from different origins, write $q_i$ for the frozen lag at $x_c$. Set the outgoing phase to $\mathrm{red}(\phi_i+(q_i-q_1)/\lambda_i)$. This applies one common retarded-time reference. Equal paths retain their original launch phases. A material trigger is re-anchored as a separate packet with its own orientation and unchanged energy.

### First downstream extremum

The vector ledger uses $p_i=h_{\rm P}n_i/\lambda_i$. The normalized momentum sum selects a **search direction only**. At exact cancellation use the first participating axis. Put $x_*=x_c+2a\hat p$, the nearest forward location where two regularized cores no longer overlap. A released packet cannot nucleate inside its source exclusion sphere. This is an explicit model length, independent of the camera and wavelength.

The solver immediately predicts the first qualifying signed temporal extremum at this location. For elapsed light travel $t$ after the front reaches $x_*$, evaluate the original packet equations with $q_i=w_i-t$. Use the rising Gaussian upper bound to seed a nearby crest and trough, then additional envelope seeds for detuned waves. Newton updates use $t\leftarrow t-f'(t)/f''(t)$, where $f'$ is the negative of the radial derivative at fixed gain and $f''$ is the corresponding second derivative. Require $ff''<0$ and $|f|\ge1.30$. Schedule the actual event at $s_{\rm hit}+2a+t$. Recheck the active field and at least two distinct participating packets at that time. If the search fails, the packets continue to travel freely and can interact with other sources. There is no unconditional cell relocation, automatic emission timer or guaranteed global earliest root.

## Cursor injection

Let $f=-B_z$ be camera forward. Use the physical pixel offset $\delta$ below and a virtual projection distance of 32 mm. This is used for aiming only.

$
d=\frac{0.032f+\delta}{|0.032f+\delta|},\quad
D=-E\cdot f,\quad x_{\rm inject}=E+d\frac{D}{d\cdot f}.
$

The plane through zero is perpendicular to $f$. If $D\le0$, substitute a safe depth of 0.05 m. A click sends both $d$ and the resulting 3D position to the native source. The detector continues to sample its own physical plane.

## Physical sensor

For columns $i=0,\ldots,3839$ and rows $j=0,\ldots,2159$, pitch $p=9.375\,10^{-6}$ m, detector centre $E$ and rotation $B$,

$$
\delta=B\,[p(i+1/2-1920),p(1080-j-1/2),0]^T,\qquad x_{ij}=E+\delta.
$$

The initial centre is $(0,0,3.048)$ m. The plane measures 36 × 20.25 mm. The native world calculates reference offset $q_E$ and reduced phase at $E$ in extended precision. To avoid subtracting nearly equal radii on the GPU, compute

$$
\Delta r=\frac{2(E-o)\cdot\delta+|\delta|^2}{|E-o+\delta|+|E-o|}.
$$

A cell introduces a weak metric delay $\Delta_m=\frac14\int K_c\,d\ell$ along the source-to-pixel segment. The rendering approximation uses the signed frozen peak times the compact cubic core in place of the full compressed oscillations. Clip each segment to the sphere and integrate with 12 midpoint samples. Only this delay uses path integration. A recoil skips the lens exactly at its launch site. Its local envelope and phase use the same physical detector positions as all other waves. The shader evaluates $W$ at $(q_E+\Delta r+\Delta_m)/w$ and advances reference phase by $(\Delta r+\Delta_m)/\lambda$ turns. Camera motion changes sampled phase naturally. For spectral selection the first-order frequency factor is $|1-\hat d\cdot dE/ds|$ at the detector centre. Fast navigation is a coordinate control and does not simulate a relativistic observer.

For resolved tones with common wavelength, sum signed amplitudes before squaring. Different wavelengths contribute separate powers. If the transverse footprint exceeds half a cycle or the local phase increment exceeds 65536 cycles, use mean-square carrier power $A^2G^2W^2/2$ for that tone. This is a display approximation. It loses unresolved interference. No physical wavelength is modified. A single snapshot is an instantaneous exposure and high carrier frequencies can alias in time.

| Selector | Response |
| --- | --- |
| Full spectrum | Unit acceptance, log-wavelength hue from violet to red and per-channel $\log(1+3I)$ compression |
| Planck | Lower endpoint to $10^{-20}$ m, violet |
| Gamma ray | $10^{-20}$ to $10^{-11}$ m, magenta to orange |
| X-ray | $10^{-11}$ to $10^{-8}$ m, blue to cyan |
| Ultraviolet | 10 to 380 nm, purple to blue |
| Visible | 380 through 750 nm, CIE 1931 2° |
| Infrared | Above 750 nm to 1 mm, warm intensity-dependent palette |
| Microwave / radio | 1 mm to $10^5$ m, teal to blue |
| Cosmological | $10^5$ m to upper endpoint, red to blue |

Ideal passbands are rectangular, lower-inclusive and upper-exclusive except that 750 nm belongs to visible and the last band includes its endpoint. Within a false-color band, interpolate the RGB anchors in spectrum.gd using $\log(\lambda/L)/\log(H/L)$. Full-spectrum hue is $.77[1-\log(\lambda/\lambda_L)/\log(\lambda_H/\lambda_L)]$ at saturation .83 and value 1. Visible response linearly interpolates the bundled 1 nm CIE samples. Multiply XYZ by

$$
\begin{pmatrix}3.2406&-1.5372&-0.4986\\-0.9689&1.8758&0.0415\\0.0557&-0.2040&1.0570\end{pmatrix}.
$$

Sum linear RGB weighted by local power before clipping negative channels. IR interpolates toward a warmer peak at high power. Full spectrum applies log(1+3I) compression. Tone mapping applies 1−exp(−70I) and sRGB transfer. The sensor has no additive background. Only presentation is downsampled.
