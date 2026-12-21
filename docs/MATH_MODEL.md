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

## Mobile packets

Packet $j$ has launch position $o_j$, unit axis $n_j$, birth $s_j$, width $R_{0j}$ and tones $(\lambda_i,A_i,\phi_i,p_i)$. Width is independently set by the emitter. The default is 0.42 m. Very long carriers can be nearly constant under a short envelope.

$$
d_j=s-s_j,\quad X_j=o_j+n_jd_j,\quad R_j=R_{0j}+0.16d_j,\quad
G_j=(R_{0j}/R_j)^{3/2}.
$$

With $y=x-X_j$, $u=1-y\cdot y/R_j^2$, $W=\max(0,u)^3$, and $\operatorname{red}(z)=z-\lfloor z+1/2\rfloor$,

$$
\theta_i=2\pi\operatorname{red}(\phi_i+n_j\cdot y/\lambda_i),\qquad
F_j(x,s)=G_jW\sum_{i\in j}A_i\cos\theta_i .
$$

Translation supplies the temporal term $-2\pi d_j/\lambda_i$ once. Adding an independent temporal phase would double it. This compact $C^2$ wavelet has an exactly zero exterior, so overlap and point contact have well-defined support. The widening envelope is a phenomenological dispersion rule. Its advancing boundary need not propagate at the carrier speed. The squared envelope integral scales as $G_j^2 R_j^3=R_{0j}^3$.

With $B_j=\sum|A_i|$, the local squared field is bounded by $B_j^2G_j^2$. Expire the packet when this upper bound drops to $\epsilon=10^{-5}$. This is a density approximation, independent of wavelength and of the observer. The scheduled expiry is

$$
s_{\rm exp}=s_j+\frac{R_{0j}}{0.16}\left[(B_j^2/\epsilon)^{1/3}-1\right].
$$

## Metric and frozen cells

Each cell has a 0D position $x_c$, signed state $\sigma_c\in\{-1,+1\}$, peak $F_c^*$ and the complete parent packets frozen at $s_c$. The regularized field has radius $a=0.035$ m. For $z=x-x_c$ define

$$
C_c(x)=\max(0,1-|z|^2/a^2)^3
\sum_{j\in c} F_j(x_c+zR_j(s_c)/a,s_c).
$$

Thus $C_c(x_c)=F_c^*$ at formation. Compression retains the parents' individual phases and directions. The total metric driver is $F=\sum_j F_j+\sum_c C_c$. Let $T=1.30$,

$$
K=F/(T+|F|),\qquad b=1+K/4,\qquad
d\ell^2=-c^2dt^2+b^2(dx^2+dy^2+dz^2).
$$

Here $K$ is the signed curvature indicator used by the automaton. Positive values expand the local spatial scale, negative values contract it and zero gives Minkowski space. The indicator is distinct from the Ricci scalar, which depends on derivatives of the metric. World::metric evaluates this constitutive law. Between events the mobile packets follow straight characteristics. Feedback uses the localized phase screen at contact. The observer approximates lensing with successive thin screens.

## Threshold search

An eligible field $f$ sums only mobile packets past their refractory distance. At least two tones must have nonzero support, including multiple released tones in one packet. Search both $g=\sigma f$ with $\sigma=\pm1$. For one interior tone put $k=2\pi n/\lambda$, $C=\sigma GA\cos\theta$, $S=\sigma GA\sin\theta$. Then

$$
\nabla W=-6u^2y/R^2,\qquad H_W=24u\,yy^T/R^4-6u^2I/R^2,
$$
$$
\nabla g_i=C\nabla W-WSk,\qquad
H_i=CH_W-S(\nabla Wk^T+k\nabla W^T)-WCkk^T .
$$

Sum these jets. A positive-definite $-H$ yields the local ascent step $(-H)^{-1}\nabla g$ by LDLᵀ. Otherwise ascend along $\nabla g/L$, with $L=\sum|GA|(W|k|^2+12/R^2)$. Backtrack by factors of two up to 12 trials. Accept a strict maximum of the signed function only if $-H$ is positive definite, the squared Newton correction is below $10^{-30}$ m² and $L$ times that squared correction is below $10^{-24}$ in field units. There are 22 iterations per seed. The solver rejects failed refinements. It uses the centre of a multi-tone packet and, for each overlapping pair, the support-weighted interior point $X_a+(X_b-X_a)R_a/(R_a+R_b)$, both centres and neighbouring crest and trough projections.

For a qualifying extremum $g\ge T$, freeze and erase **every eligible packet with interior support there**, including all its tones. The sign gives the saturated state $E_{\rm cell}=\sigma E_{\rm sat}$ with $E_{\rm sat}=1$ model unit. The actual signed peak is also retained. No stored parent propagates or decays while frozen. The first successful local solution in traversal order resolves competing extrema.

For relative separation $d$ and velocity $v$, an overlap probe uses the larger of the lower bound $(|d|-R_a-R_b)/(|v|+0.32)$ and $\min(R_a,R_b)/(8(|v|+0.32))$. A future closest approach $-d\cdot v/|v|^2$ can shorten that interval. If a probe qualifies, 36 bisections refine the interval using the same signed search. Contacts, arming and expiry can preempt probes. Initial injection is tested immediately.

**Limit of the solver.** The equations for derivatives and the support contact are analytic. The extremum search and temporal brackets are numerical. There may be many sub-envelope carrier extrema, a transient excursion between probes, a degenerate Hessian or a change of local solution during bisection. This method does not certify the global extremum or the earliest crossing for arbitrary spectra. No microscopic uniform time step is introduced.

## Contact and stimulated emission

For a cell point and a packet at the current instant set $d=X-x_c$, $r=R$, $\alpha=0.16$, $A=1-\alpha^2$, $B=d\cdot n-r\alpha$ and $D=d\cdot d-r^2$. The hit solves $Ah^2+2Bh+D=0$. If $D\le0$, use $h=0$. Otherwise require $B<0$ and $\Delta=B^2-AD\ge0$. The stable first root is $h=D/(-B+\sqrt{\Delta})$. This tests the swept support even across a long frame.

At the hit let $d_\perp=d-n(d\cdot n)$ and $M=C_c(x_c+a d_\perp/(2r))$, evaluated with hit-time geometry. The incident phase shift is $\delta=M/[8(1+|M|)]$ cycles. The outgoing packet starts at $x_c$ with the incident hit width. Preserve each tone's wavelength and momentum. Carry its attenuated centre amplitude $A_i'=G_j A_i$ and its phase at $x_c$, adding $\delta$ only for the incident tones. Frozen parents use their own freeze times. The phase at an envelope boundary is the analytic carrier phase, even when the envelope vanishes there.

Each injected tone has momentum $p_i=h_{\rm P}n_i/\lambda_i$, $h_{\rm P}=6.62607015\,10^{-34}$ J s. The outgoing axis is $\sum p_i/|\sum p_i|$, with incident direction as the convention at exact zero. The original momentum vectors remain in the bundle. This preserves the vector ledger while the new common propagation axis models collective transport. Amplitude normalization and signed cell saturation are phenomenological. They do not assert conservation of electromagnetic energy.

Remove the cell immediately. The new packet can contact other cells, but it cannot nucleate until its centre travels 0.22 m. Recheck at that event. The refractory interval prevents a stationary release and collapse cycle.

## Sensor equations

Use $3840\times2160$ pixels of pitch 9.375 µm, a $36\times20.25$ mm gate and a 32 mm rectilinear lens. With pixel-centre coordinates $(u,v)$ normalized to the gate, the world ray is the camera basis times the unit vector along $(36(u-.5),-20.25(v-.5),-32)$. The initial eye is $(0,0,3.048)$ m looking down $-z$.

For packet centre relative to the eye $p$, unit ray $l$, $z=l\cdot p$, $b=(zl-p)/R$ and $q=b\cdot b$, the normalized chord is $[\max(-\sqrt{1-q},-z/R),\sqrt{1-q}]$ for $q<1$. Discard empty intervals. Use 12 midpoint samples $t_m$ over its length $D$. Let $w_m=\max(0,1-q-t_m^2)^3$, $N=R/\lambda$, and $\eta=1-\operatorname{smoothstep}(.18,.48,N\max(|l\cdot n|D/12,\mathrm{pitch}(z)/R))$ where $\mathrm{pitch}(z)=\max(z,0)0.009375/32$. A display-only cap of $10^5$ on $N$ protects shader trigonometry. The signed phase includes accumulated screen offset $0.065\sum K_{\rm screen}$ turns.

$$
P_i=(GA_i)^2\frac{D}{12}\sum_m w_m^2[(1-\eta)/2+\eta\cos^2\theta_m].
$$

The unresolved term uses mean-square carrier power. This is a normalized column response in arbitrary units. Separate visible tones contribute independent intensities, so coherent optical cross terms are not reconstructed by this view. The simulator superposes signed amplitudes before collapse.

| Selector | Response |
| --- | --- |
| Full spectrum | Unit acceptance, log-wavelength hue from violet to red and per-channel $\log(1+3I)$ compression |
| Planck | Lower endpoint to $10^{-20}$ m, violet phase contours |
| Gamma ray | $10^{-20}$ to $10^{-11}$ m, magenta to orange |
| X-ray | $10^{-11}$ to $10^{-8}$ m, blue to cyan |
| Ultraviolet | 10 to 380 nm, purple to blue |
| Visible | 380 through 750 nm, CIE 1931 2° |
| Infrared | Above 750 nm to 1 mm, warm intensity-dependent palette |
| Microwave / radio | 1 mm to $10^5$ m, phase-referenced coherent I/Q |
| Cosmological | $10^5$ m to upper endpoint, projected envelope gradient |

Ideal passbands are rectangular, lower-inclusive and upper-exclusive except that 750 nm belongs to visible and the last band includes its endpoint. Within a false-color band, interpolate the RGB anchors in spectrum.gd using $\log(\lambda/L)/\log(H/L)$. Full-spectrum hue is $.77[1-\log(\lambda/\lambda_L)/\log(\lambda_H/\lambda_L)]$ at saturation .83 and value 1. Visible response linearly interpolates the bundled 1 nm CIE samples. Multiply XYZ by

$$
\begin{pmatrix}3.2406&-1.5372&-0.4986\\-0.9689&1.8758&0.0415\\0.0557&-0.2040&1.0570\end{pmatrix}.
$$

Sum linear RGB before clipping negative display channels. Ordinary intensity is $I=3.8\sum_i P_i\,RGB_i$. Radio uses one quarter of this plus $\left|\sum_i\sqrt{2.85P_i\,RGB_i}\exp(i\theta_{i,\rm ref})\right|^2$ componentwise, referencing the ray point nearest world zero. The long-wave diagnostic adds the magnitude of the projected signed envelope derivative up to a constant. The thermal palette brightens with power. These are false-color displays, not calibrated thermometry or astronomical measurements.

Cell screens apply $K_{\rm screen}=F_c^*/(T+|F_c^*|)\exp(-.32q)$ within five core radii. The ray is renormalized after subtracting $.028K_{\rm screen}b$. Mobile screens use the signed chord mean and coefficient .015. Contours compress the number of visible oscillations to $3+\log_2(1+\max(0,\log_{10}(R/\lambda)))$. The V switch removes the optional overlay. Full-spectrum, Planck and radio retain their mode-specific phase graphics. Tone mapping applies $1-\exp(-1.6I)$, the sRGB transfer function and a dark instrument background. Detector curves, contour choices, lens previews and floating-point display limits never feed the native world.
