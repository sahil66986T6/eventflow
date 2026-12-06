import React, { useEffect, useState } from 'react';
import { Link, useNavigate, useParams } from 'react-router-dom';
import { Calendar, MapPin, User, Tag, CheckCircle2, Clock, Edit, ArrowLeft } from 'lucide-react';
import { apiFetch } from '../services/api';
import { EventItem } from '../types';
import { useAuth } from '../context/AuthContext';
import { useToast } from '../context/ToastContext';
import { StatusBadge } from '../components/StatusBadge';
import { ConfirmDialog } from '../components/ConfirmDialog';
import { formatDateTime } from '../components/EventCard';

export const EventDetailsPage: React.FC = () => {
  const { id } = useParams();
  const { user } = useAuth();
  const { showToast } = useToast();
  const navigate = useNavigate();

  const [event, setEvent] = useState<EventItem | null>(null);
  const [loading, setLoading] = useState(true);
  const [selectedTierId, setSelectedTierId] = useState<number>(0);
  const [promoCode, setPromoCode] = useState('');
  const [promoDiscount, setPromoDiscount] = useState<number>(0);
  const [submitting, setSubmitting] = useState(false);
  const [cancelConfirmOpen, setCancelConfirmOpen] = useState(false);

  const load = async () => {
    setLoading(true);
    try {
      const res = await apiFetch<{ event: EventItem }>(`/api/events/${id}`);
      setEvent(res.event);
      if (res.event.tiers.length > 0 && selectedTierId === 0) {
        const avail = res.event.tiers.find((t) => t.available > 0) || res.event.tiers[0];
        setSelectedTierId(avail.id);
      }
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Failed to load event', 'error');
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    load();
  }, [id]);

  const validatePromo = async () => {
    if (!promoCode.trim() || !event) return;
    try {
      const res = await apiFetch<{ discountPercent: number; code: string }>('/api/promo/validate', {
        method: 'POST',
        body: JSON.stringify({ code: promoCode.trim(), eventId: event.id }),
      });
      setPromoDiscount(res.discountPercent);
      showToast(`Promo ${res.code} applied: ${res.discountPercent}% off!`, 'success');
    } catch (err) {
      setPromoDiscount(0);
      showToast(err instanceof Error ? err.message : 'Invalid promo code', 'error');
    }
  };

  const handleRegister = async () => {
    if (!event || !selectedTierId) return;
    setSubmitting(true);
    try {
      const res = await apiFetch<{ qrCode: string; totalPaid: number }>(`/api/events/${event.id}/register`, {
        method: 'POST',
        body: JSON.stringify({ tierId: selectedTierId, promoCode: promoDiscount > 0 ? promoCode.trim() : '' }),
      });
      showToast(`Registered! Ticket QR: ${res.qrCode}`, 'success');
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Registration failed', 'error');
    } finally {
      setSubmitting(false);
    }
  };

  const handleJoinWaitlist = async () => {
    if (!event) return;
    setSubmitting(true);
    try {
      const res = await apiFetch<{ position: number }>(`/api/events/${event.id}/waitlist`, {
        method: 'POST',
        body: JSON.stringify({ tierId: selectedTierId }),
      });
      showToast(`Added to waitlist at position #${res.position}`, 'info');
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Could not join waitlist', 'error');
    } finally {
      setSubmitting(false);
    }
  };

  const handlePublish = async () => {
    if (!event) return;
    try {
      await apiFetch(`/api/events/${event.id}/publish`, { method: 'POST' });
      showToast('Event published!', 'success');
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Publish failed', 'error');
    }
  };

  const handleCancelEvent = async () => {
    if (!event) return;
    setSubmitting(true);
    try {
      await apiFetch(`/api/events/${event.id}/cancel`, { method: 'POST' });
      showToast('Event cancelled', 'warning');
      setCancelConfirmOpen(false);
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Cancel failed', 'error');
    } finally {
      setSubmitting(false);
    }
  };

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading event details...</div>;
  if (!event) return <div className="py-12 text-center text-sm text-slate-500">Event not found.</div>;

  const canManage = user && (user.role === 'ADMIN' || (user.role === 'ORGANIZER' && user.id === event.organizerId));
  const selectedTier = event.tiers.find((t) => t.id === selectedTierId);
  const finalPrice = selectedTier ? Math.max(0, selectedTier.price * (1 - promoDiscount / 100)).toFixed(2) : '0.00';
  const isFull = event.spotsRemaining <= 0;
  const isOpen = event.status === 'PUBLISHED' || event.status === 'ONGOING';

  return (
    <div className="space-y-6">
      <button onClick={() => navigate(-1)} className="inline-flex items-center gap-1.5 text-xs font-medium text-slate-500 hover:text-slate-900 dark:hover:text-white">
        <ArrowLeft className="w-3.5 h-3.5" /> Back
      </button>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-2xl overflow-hidden shadow-sm">
        <div className="relative h-56 sm:h-72 bg-slate-900">
          <img src={event.imageUrl || '/images/events/tech.svg'} alt={event.title} className="w-full h-full object-cover" />
          <div className="absolute inset-0 bg-gradient-to-t from-slate-950/80 via-transparent to-transparent" />
          <div className="absolute bottom-5 left-6 right-6 flex flex-col sm:flex-row sm:items-end justify-between gap-4">
            <div>
              <div className="flex items-center gap-2 mb-2">
                <StatusBadge status={event.status} />
                <span className="px-2.5 py-0.5 rounded-full text-xs font-medium bg-white/20 text-white backdrop-blur-sm">{event.category}</span>
              </div>
              <h1 className="text-2xl sm:text-3xl font-bold text-white">{event.title}</h1>
            </div>
            {canManage && (
              <div className="flex flex-wrap gap-2">
                <Link to={`/events/${event.id}/edit`} className="px-3 py-1.5 rounded-lg bg-white/90 text-slate-900 text-xs font-semibold hover:bg-white flex items-center gap-1">
                  <Edit className="w-3.5 h-3.5" /> Edit
                </Link>
                {event.status === 'DRAFT' && (
                  <button onClick={handlePublish} className="px-3 py-1.5 rounded-lg bg-emerald-600 text-white text-xs font-semibold hover:bg-emerald-700">
                    Publish Event
                  </button>
                )}
                {(event.status === 'DRAFT' || event.status === 'PUBLISHED' || event.status === 'ONGOING') && (
                  <button onClick={() => setCancelConfirmOpen(true)} className="px-3 py-1.5 rounded-lg bg-rose-600 text-white text-xs font-semibold hover:bg-rose-700">
                    Cancel Event
                  </button>
                )}
              </div>
            )}
          </div>
        </div>

        <div className="p-6 grid grid-cols-1 lg:grid-cols-3 gap-8">
          <div className="lg:col-span-2 space-y-6">
            <div>
              <h2 className="text-sm font-semibold text-slate-900 dark:text-white uppercase tracking-wider">About This Event</h2>
              <p className="mt-2 text-sm text-slate-600 dark:text-slate-300 leading-relaxed whitespace-pre-line">{event.description}</p>
            </div>

            <div className="grid grid-cols-1 sm:grid-cols-2 gap-4 pt-4 border-t border-slate-100 dark:border-slate-800 text-sm">
              <div className="flex items-start gap-3">
                <Calendar className="w-4 h-4 text-indigo-600 mt-0.5" />
                <div>
                  <p className="text-xs text-slate-500">Schedule</p>
                  <p className="font-medium text-slate-900 dark:text-white">{formatDateTime(event.startTime)}</p>
                  <p className="text-xs text-slate-500">to {formatDateTime(event.endTime)}</p>
                </div>
              </div>
              <div className="flex items-start gap-3">
                <MapPin className="w-4 h-4 text-indigo-600 mt-0.5" />
                <div>
                  <p className="text-xs text-slate-500">Venue</p>
                  <p className="font-medium text-slate-900 dark:text-white">{event.venueName}</p>
                  <p className="text-xs text-slate-500">{event.venueLocation}</p>
                </div>
              </div>
              <div className="flex items-start gap-3">
                <User className="w-4 h-4 text-indigo-600 mt-0.5" />
                <div>
                  <p className="text-xs text-slate-500">Featured Speaker & Organizer</p>
                  <p className="font-medium text-slate-900 dark:text-white">{event.speakerName || 'TBA'}</p>
                  <p className="text-xs text-slate-500">Hosted by {event.organizerName}</p>
                </div>
              </div>
              <div className="flex items-start gap-3">
                <Tag className="w-4 h-4 text-indigo-600 mt-0.5" />
                <div>
                  <p className="text-xs text-slate-500">Capacity & Resources</p>
                  <p className="font-medium text-slate-900 dark:text-white">{event.totalSold} / {event.maxCapacity} registered</p>
                  {event.resources.length > 0 && (
                    <p className="text-xs text-slate-500">{event.resources.join(', ')}</p>
                  )}
                </div>
              </div>
            </div>
          </div>

          {/* Registration / Ticket Box */}
          <div className="bg-slate-50 dark:bg-slate-800/50 border border-slate-200 dark:border-slate-800 rounded-xl p-5 h-fit space-y-4">
            <h3 className="text-base font-semibold text-slate-900 dark:text-white">Registration & Tickets</h3>

            {event.myRegistration ? (
              <div className="p-4 rounded-xl bg-emerald-50 dark:bg-emerald-950/40 border border-emerald-200 dark:border-emerald-800 space-y-2">
                <div className="flex items-center gap-2 text-emerald-700 dark:text-emerald-300 font-semibold text-sm">
                  <CheckCircle2 className="w-4 h-4" /> You are registered!
                </div>
                <p className="text-xs font-mono text-emerald-800 dark:text-emerald-200">QR: {event.myRegistration.qrCode}</p>
                <Link to="/tickets" className="inline-block text-xs font-semibold text-indigo-600 dark:text-indigo-400 hover:underline">
                  View QR Ticket →
                </Link>
              </div>
            ) : event.myWaitlist ? (
              <div className="p-4 rounded-xl bg-amber-50 dark:bg-amber-950/40 border border-amber-200 dark:border-amber-800 space-y-1">
                <div className="flex items-center gap-2 text-amber-700 dark:text-amber-300 font-semibold text-sm">
                  <Clock className="w-4 h-4" /> On Waitlist (#{event.myWaitlist.position})
                </div>
                <p className="text-xs text-amber-700/80 dark:text-amber-300/80">
                  You will be automatically promoted if a registered attendee cancels.
                </p>
              </div>
            ) : !isOpen ? (
              <p className="text-xs text-slate-500">Registration is closed ({event.status}).</p>
            ) : (
              <>
                <div className="space-y-2">
                  {event.tiers.map((tier) => (
                    <label
                      key={tier.id}
                      className={`block p-3 rounded-xl border cursor-pointer transition-colors ${
                        selectedTierId === tier.id
                          ? 'border-indigo-600 bg-indigo-50/50 dark:bg-indigo-950/30'
                          : 'border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-900'
                      }`}
                    >
                      <div className="flex items-center justify-between">
                        <div className="flex items-center gap-2">
                          <input
                            type="radio"
                            name="tier"
                            checked={selectedTierId === tier.id}
                            onChange={() => setSelectedTierId(tier.id)}
                          />
                          <span className="text-sm font-semibold text-slate-900 dark:text-white">{tier.name}</span>
                        </div>
                        <span className="text-sm font-bold text-slate-900 dark:text-white">${tier.price}</span>
                      </div>
                      <p className="text-xs text-slate-500 mt-1 pl-5">{tier.description} · {tier.available} left</p>
                    </label>
                  ))}
                </div>

                {!isFull && (
                  <div className="flex gap-2">
                    <input
                      value={promoCode}
                      onChange={(e) => setPromoCode(e.target.value)}
                      placeholder="Promo code (e.g. WELCOME20)"
                      className="flex-1 px-3 py-2 text-xs rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-900"
                    />
                    <button
                      type="button"
                      onClick={validatePromo}
                      className="px-3 py-2 text-xs font-medium rounded-lg border border-slate-200 dark:border-slate-700 hover:bg-slate-100 dark:hover:bg-slate-800"
                    >
                      Apply
                    </button>
                  </div>
                )}

                {isFull ? (
                  <button
                    onClick={handleJoinWaitlist}
                    disabled={submitting}
                    className="w-full py-2.5 px-4 rounded-lg bg-amber-600 hover:bg-amber-700 text-white text-sm font-semibold disabled:opacity-50"
                  >
                    {submitting ? 'Joining...' : `Join Waitlist (${event.waitlistCount} waiting)`}
                  </button>
                ) : (
                  <button
                    onClick={handleRegister}
                    disabled={submitting || !selectedTier || selectedTier.available <= 0}
                    className="w-full py-2.5 px-4 rounded-lg bg-indigo-600 hover:bg-indigo-700 text-white text-sm font-semibold disabled:opacity-50"
                  >
                    {submitting ? 'Confirming...' : `Register Now — $${finalPrice}`}
                  </button>
                )}
              </>
            )}
          </div>
        </div>
      </div>

      <ConfirmDialog
        open={cancelConfirmOpen}
        title="Cancel Event"
        message={`Are you sure you want to cancel "${event.title}"? All registered attendees will be notified.`}
        confirmLabel="Yes, Cancel Event"
        danger
        loading={submitting}
        onConfirm={handleCancelEvent}
        onCancel={() => setCancelConfirmOpen(false)}
      />
    </div>
  );
};
